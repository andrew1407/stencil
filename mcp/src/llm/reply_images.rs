//! The pictures and clips a model reply carries (`llm-providers.md` §6.6): each wire's media parts, checked
//! against providers.json → `replyImages` into the canonical `{ mediaType, data }`; the rest are
//! dropped and counted, never an error. Twin of `browser/js/llm/replyImages.js`.

use std::sync::LazyLock;

use base64::Engine;
use serde_json::Value;

use super::ImageAttachment;

/// providers.json → `replyImages`: what one reply may carry.
pub struct ReplyImageCaps {
    pub max_count: usize,
    pub max_bytes: usize,
    pub max_clip_bytes: usize,
    pub max_side: u32,
    pub media_types: Vec<String>,
    pub clip_types: Vec<String>,
    pub mp4_brands: Vec<String>,
}

fn strings(v: &Value, key: &str) -> Vec<String> {
    v[key]
        .as_array()
        .unwrap_or_else(|| panic!("providers.json: replyImages.{key} must be an array"))
        .iter()
        .filter_map(|t| t.as_str().map(str::to_string))
        .collect()
}

pub static REPLY_IMAGES: LazyLock<ReplyImageCaps> = LazyLock::new(|| {
    let asset: Value =
        serde_json::from_str(include_str!("../../../common/config/llm/providers.json"))
            .expect("canonical common/config/llm/providers.json is not valid JSON");
    let caps = &asset["replyImages"];
    let number = |key: &str| {
        caps[key].as_u64().unwrap_or_else(|| panic!("providers.json: replyImages.{key} must be a number"))
    };
    ReplyImageCaps {
        max_count: number("maxCount") as usize,
        max_bytes: number("maxBytes") as usize,
        max_clip_bytes: number("maxClipBytes") as usize,
        max_side: number("maxSide") as u32,
        media_types: strings(caps, "mediaTypes"),
        clip_types: strings(caps, "clipTypes"),
        mp4_brands: strings(caps, "mp4Brands"),
    }
});

/// A clip (GIF, MP4, WebM) rather than a still picture (`llm-chat.md` §14.6).
pub fn is_clip_type(media_type: &str) -> bool {
    REPLY_IMAGES.clip_types.iter().any(|t| t == media_type)
}

/// Each type's leading bytes; `None` matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4
/// is a box size, then ftyp and a major brand checked against `mp4Brands`).
const SIGNATURES: [(&str, &[Option<u8>]); 6] = [
    ("image/png", &[Some(0x89), Some(b'P'), Some(b'N'), Some(b'G'), Some(0x0D), Some(0x0A), Some(0x1A), Some(0x0A)]),
    ("image/jpeg", &[Some(0xFF), Some(0xD8), Some(0xFF)]),
    ("image/webp", &[Some(b'R'), Some(b'I'), Some(b'F'), Some(b'F'), None, None, None, None, Some(b'W'), Some(b'E'), Some(b'B'), Some(b'P')]),
    ("image/gif", &[Some(b'G'), Some(b'I'), Some(b'F'), Some(b'8'), None, Some(b'a')]),
    ("video/mp4", &[None, None, None, None, Some(b'f'), Some(b't'), Some(b'y'), Some(b'p')]),
    ("video/webm", &[Some(0x1A), Some(0x45), Some(0xDF), Some(0xA3)]),
];

fn signed(media_type: &str, sig: &[Option<u8>], head: &[u8]) -> bool {
    let brand = || head.get(8..12).and_then(|b| std::str::from_utf8(b).ok());
    head.len() >= sig.len()
        && sig.iter().zip(head).all(|(want, got)| want.is_none_or(|w| w == *got))
        && (media_type != "video/mp4" || brand().is_some_and(|b| REPLY_IMAGES.mp4_brands.iter().any(|m| m == b)))
        && (media_type != "image/gif" || matches!(head[4], b'7' | b'9'))
}

/// Padded standard base64 that tolerates non-zero trailing bits, as `atob` does.
pub const BASE64: base64::engine::GeneralPurpose = base64::engine::GeneralPurpose::new(
    &base64::alphabet::STANDARD,
    base64::engine::GeneralPurposeConfig::new().with_decode_allow_trailing_bits(true),
);

fn is_padded_base64(b64: &str) -> bool {
    let body = b64.trim_end_matches('=');
    let pad = b64.len() - body.len();
    b64.len().is_multiple_of(4)
        && pad <= 2
        && body.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'+' || c == b'/')
}

/// The allowed type whose signature the payload starts with, if any.
fn sniff(b64: &str) -> Option<&'static str> {
    let head = BASE64.decode(b64.get(..16)?).ok()?;
    SIGNATURES
        .iter()
        .find(|(t, sig)| REPLY_IMAGES.media_types.iter().any(|m| m == t) && signed(t, sig, &head))
        .map(|(t, _)| *t)
}

/// One candidate → the canonical image, or `None`. A declared type must agree with the bytes.
pub fn reply_image_of(declared: Option<&str>, data: Option<&str>) -> Option<ImageAttachment> {
    let b64: String = data?.chars().filter(|c| !c.is_whitespace()).collect();
    if b64.is_empty() || !is_padded_base64(&b64) {
        return None;
    }
    let decoded = b64.len() / 4 * 3 - (b64.len() - b64.trim_end_matches('=').len());
    if decoded > REPLY_IMAGES.max_clip_bytes {
        return None;
    }
    let sniffed = sniff(&b64)?;
    if declared.is_some_and(|d| !d.is_empty() && d.to_ascii_lowercase() != sniffed) {
        return None;
    }
    if !is_clip_type(sniffed) && decoded > REPLY_IMAGES.max_bytes {
        return None;
    }
    Some(ImageAttachment { media_type: sniffed.to_string(), data: b64 })
}

/// A `data:<type>;base64,` URL candidate; any other URL is never fetched (model output is data).
pub fn reply_image_of_url(url: Option<&str>) -> Option<ImageAttachment> {
    let url = url?.trim();
    let rest = url.get(..5).filter(|p| p.eq_ignore_ascii_case("data:")).map(|_| &url[5..])?;
    let semi = rest.find(';')?;
    let (kind, tail) = rest.split_at(semi);
    let (major, minor) = kind.split_once('/')?;
    let minor_ok = |c: char| c.is_ascii_alphanumeric() || ".+-".contains(c);
    if major.is_empty() || !major.chars().all(|c| c.is_ascii_alphabetic()) || minor.is_empty() || !minor.chars().all(minor_ok) {
        return None;
    }
    let data = tail.get(..8).filter(|p| p.eq_ignore_ascii_case(";base64,")).map(|_| &tail[8..])?;
    reply_image_of(Some(kind), Some(data))
}

fn list(v: &Value) -> &[Value] {
    v.as_array().map(Vec::as_slice).unwrap_or_default()
}

/// An `image_url` part, or a `video_url` one: its URL bare or as `{ url }`.
fn openai_part(p: &Value) -> Option<ImageAttachment> {
    let v = if p["type"] == "video_url" { &p["video_url"] } else { &p["image_url"] };
    reply_image_of_url(v.as_str().or(v["url"].as_str()))
}

/// Each wire's image candidates in reply order (`None` = unreadable, counted as dropped).
fn candidates(wire: &str, r: &Value) -> Vec<Option<ImageAttachment>> {
    match wire {
        "ollama" => list(&r["message"]["images"]).iter().map(|d| reply_image_of(None, d.as_str())).collect(),
        "openai" => {
            let msg = &r["choices"][0]["message"];
            let parts = list(&msg["content"]).iter().filter(|p| p["type"] == "image_url" || p["type"] == "video_url");
            parts.chain(list(&msg["images"])).map(openai_part).collect()
        }
        "server" => list(&r["images"])
            .iter()
            .map(|i| reply_image_of(i["mediaType"].as_str(), i["data"].as_str()))
            .collect(),
        "anthropic" => list(&r["content"])
            .iter()
            .filter(|b| b["type"] == "image")
            .map(|b| {
                let s = &b["source"];
                (s["type"] == "base64").then(|| reply_image_of(s["media_type"].as_str(), s["data"].as_str()))?
            })
            .collect(),
        _ => Vec::new(),
    }
}

/// A parsed reply on `wire` → its kept pictures (at most `maxCount`, reply order) and the
/// count dropped.
pub fn reply_images(wire: &str, reply: &Value) -> (Vec<ImageAttachment>, usize) {
    let mut kept = Vec::new();
    let mut dropped = 0;
    for candidate in candidates(wire, reply) {
        match candidate {
            Some(image) if kept.len() < REPLY_IMAGES.max_count => kept.push(image),
            _ => dropped += 1,
        }
    }
    (kept, dropped)
}

/// openai-compat `content` as text: the string itself, or its text parts joined; `None` else.
pub fn openai_text(content: &Value) -> Option<String> {
    match content {
        Value::String(s) => Some(s.clone()),
        Value::Array(parts) => Some(
            parts
                .iter()
                .filter(|p| p["type"] == "text")
                .filter_map(|p| p["text"].as_str())
                .collect(),
        ),
        _ => None,
    }
}
