//! Attachments — reading a local image into a §7 vision attachment.

use super::{ImageAttachment, MAX_IMAGE_BYTES};

/// providers.json `attachments.mediaTypes` (§7): each attachable extension's media type.
static ATTACHABLE: std::sync::LazyLock<serde_json::Value> = std::sync::LazyLock::new(|| {
    let asset: serde_json::Value =
        serde_json::from_str(include_str!("../../../common/config/llm/providers.json"))
            .expect("canonical common/config/llm/providers.json is not valid JSON");
    asset["attachments"]["mediaTypes"].clone()
});

/// Try to read a local image file into a vision attachment (contract §7 media types). A
/// URL / missing path yields no note; an unsupported, oversized or unreadable file does.
pub fn attach_local_image(input: &str) -> (Option<ImageAttachment>, Option<String>) {
    let path = std::path::Path::new(input);
    if !path.is_file() {
        return (None, None);
    }

    let extension = path
        .extension()
        .map(|e| e.to_string_lossy().to_ascii_lowercase())
        .unwrap_or_default();
    let media_type = match ATTACHABLE[extension.as_str()].as_str() {
        Some(media_type) => media_type,
        None => {
            let other = extension.as_str();
            return (
                None,
                Some(format!(
                    "note: input '{input}' (.{other}) is not an attachable image type \
                     (png/jpg/webp/gif) — the LLM was sent text only"
                )),
            );
        }
    };

    match std::fs::metadata(path) {
        Ok(meta) if meta.len() > MAX_IMAGE_BYTES => {
            return (
                None,
                Some(format!(
                    "note: input '{input}' is {} bytes, over the {MAX_IMAGE_BYTES}-byte \
                     attachment cap — the LLM was sent text only",
                    meta.len()
                )),
            );
        }
        Ok(_) => {}
        Err(e) => {
            return (
                None,
                Some(format!(
                    "note: could not stat input '{input}' ({e}) — the LLM was sent text only"
                )),
            );
        }
    }

    match std::fs::read(path) {
        Ok(bytes) => {
            use base64::Engine;
            let data = base64::engine::general_purpose::STANDARD.encode(&bytes);
            (
                Some(ImageAttachment {
                    media_type: media_type.to_string(),
                    data,
                }),
                None,
            )
        }
        Err(e) => (
            None,
            Some(format!(
                "note: could not read input '{input}' ({e}) — the LLM was sent text only"
            )),
        ),
    }
}

/// Wrap contour-rendered PNG bytes as the §7 edge-map attachment. `None` when the render
/// alone is over the 8 MiB cap — the edge map is best-effort and is dropped silently.
pub fn edge_map_attachment(bytes: &[u8]) -> Option<ImageAttachment> {
    if bytes.len() as u64 > MAX_IMAGE_BYTES {
        return None;
    }
    use base64::Engine;
    Some(ImageAttachment {
        media_type: "image/png".to_string(),
        data: base64::engine::general_purpose::STANDARD.encode(bytes),
    })
}

