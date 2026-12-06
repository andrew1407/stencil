//! A reply clip's frame size (`llm-chat.md` §14.6) straight from its container header: a GIF's
//! logical screen, an MP4's first visual track (`moov/trak/tkhd`), a WebM's first video track
//! (`Segment/Tracks/TrackEntry/Video` PixelWidth/PixelHeight). `None` when the header does not say.

use crate::imagesize;

/// MP4/ISO-BMFF containers the walk descends into on the way to `tkhd`.
const MP4_PATH: [&[u8; 4]; 2] = [b"moov", b"trak"];

/// EBML ids: Segment, Tracks, TrackEntry, Video (descended in that order); PixelWidth, PixelHeight.
const WEBM_PATH: [u64; 4] = [0x1853_8067, 0x1654_AE6B, 0xAE, 0xE0];
const PIXEL_WIDTH: u64 = 0xB0;
const PIXEL_HEIGHT: u64 = 0xBA;

/// The frame size of `bytes` as `media_type`, when its header carries one.
pub fn frame_size(media_type: &str, bytes: &[u8]) -> Option<(u32, u32)> {
    let size = match media_type {
        "video/mp4" => mp4_boxes(bytes, 0),
        "video/webm" => {
            let (width, height) = webm_elements(bytes, 0);
            width.zip(height)
        }
        _ => imagesize::sniff(bytes),
    }?;
    (size.0 > 0 && size.1 > 0).then_some(size)
}

fn be(b: &[u8], at: usize, n: usize) -> Option<u64> {
    Some(b.get(at..at + n)?.iter().fold(0u64, |acc, &x| acc << 8 | u64::from(x)))
}

/// Walk the boxes of `b`; `depth` indexes [`MP4_PATH`], past which a `tkhd` answers.
fn mp4_boxes(b: &[u8], depth: usize) -> Option<(u32, u32)> {
    let mut at = 0;
    while at + 8 <= b.len() {
        let (mut size, kind) = (be(b, at, 4)? as usize, &b[at + 4..at + 8]);
        let mut header = 8;
        if size == 1 {
            size = usize::try_from(be(b, at + 8, 8)?).ok()?;
            header = 16;
        } else if size == 0 {
            size = b.len() - at;
        }
        if size < header || at.checked_add(size)? > b.len() {
            return None;
        }
        let body = &b[at + header..at + size];
        let found = match MP4_PATH.get(depth) {
            Some(want) if kind == *want => mp4_boxes(body, depth + 1),
            None if kind == b"tkhd" => tkhd_size(body),
            _ => None,
        };
        if found.is_some() {
            return found;
        }
        at += size;
    }
    None
}

/// `tkhd`'s width and height, 16.16 fixed point after the version's times and the matrix; a
/// track with no picture (audio) is 0x0, which [`frame_size`] skips by walking on.
fn tkhd_size(body: &[u8]) -> Option<(u32, u32)> {
    let at = if *body.first()? == 1 { 88 } else { 76 };
    let (w, h) = ((be(body, at, 4)? >> 16) as u32, (be(body, at + 4, 4)? >> 16) as u32);
    (w > 0 && h > 0).then_some((w, h))
}

/// An EBML variable-length number at `at`: (value, length); `mask` keeps the marker bit off.
fn vint(b: &[u8], at: usize, mask: bool) -> Option<(u64, usize)> {
    let first = *b.get(at)?;
    let len = first.leading_zeros() as usize + 1;
    if len > 8 {
        return None;
    }
    let raw = be(b, at, len)?;
    Some((if mask { raw & ((1u64 << (7 * len)) - 1) } else { raw }, len))
}

/// The first PixelWidth and PixelHeight down [`WEBM_PATH`] from `depth`, an unknown-size element
/// on the path read to the end of `b`.
fn webm_elements(b: &[u8], depth: usize) -> (Option<u32>, Option<u32>) {
    let (mut width, mut height) = (None, None);
    let mut at = 0;
    while at < b.len() && (width.is_none() || height.is_none()) {
        let Some((id, id_len)) = vint(b, at, false) else { break };
        let Some((size, size_len)) = vint(b, at + id_len, true) else { break };
        let start = at + id_len + size_len;
        let unknown = size == (1u64 << (7 * size_len)) - 1;
        let end = if unknown { b.len() } else { start.saturating_add(size as usize).min(b.len()) };
        if start > end {
            break;
        }
        let body = &b[start..end];
        if WEBM_PATH.get(depth) == Some(&id) {
            let (w, h) = webm_elements(body, depth + 1);
            width = width.or(w);
            height = height.or(h);
        } else if depth == WEBM_PATH.len() && (id == PIXEL_WIDTH || id == PIXEL_HEIGHT) {
            let value = be(body, 0, body.len().min(4)).map(|v| v as u32);
            if id == PIXEL_WIDTH { width = width.or(value) } else { height = height.or(value) }
        } else if unknown {
            break;
        }
        at = end;
    }
    (width, height)
}

#[cfg(test)]
#[path = "clip_size_tests.rs"]
mod tests;
