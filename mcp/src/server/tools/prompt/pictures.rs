//! The pictures and clips a `stencil_prompt` reply carried (`llm-chat.md` §14.5–§14.6): each kept one
//! written as it came into `output_dir` under its §14.3 name, made free against the files there,
//! measured from its header (past `maxSide` or `maxPixels` dropped), listed, and previewed on request.

use std::fmt::Write;
use std::io::Write as _;
use std::path::Path;

use schemars::JsonSchema;
use serde::Serialize;

use super::clip_size;
use crate::llm::{is_clip_type, too_large, ImageAttachment};
use crate::server::tools::preview::Previews;

/// §14.3 when nothing named the turn.
pub const GENERATED_IMAGE: &str = "Generated image";

/// Free names tried per picture before the write gives up.
const MAX_SUFFIX: usize = 1000;

/// One written picture or clip as the payload lists it; a video whose container header names no
/// frame size has no `width`/`height`.
#[derive(Serialize, JsonSchema)]
pub struct PromptPicture {
    pub path: String,
    /// `picture` or `clip` (a GIF, MP4 or WebM).
    pub kind: &'static str,
    #[serde(rename = "mediaType")]
    pub media_type: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub width: Option<u32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub height: Option<u32>,
}

/// Every picture a turn kept (both §7 rounds), the count dropped, and their previews.
#[derive(Default)]
pub struct Pictures {
    pub written: Vec<PromptPicture>,
    pub dropped: usize,
    pub failures: Vec<String>,
    pub previews: Previews,
}

/// §14: one line however many were dropped, its count spelled per case.
pub fn dropped_line(n: usize) -> Option<String> {
    match n {
        0 => None,
        1 => Some("1 picture from the model was dropped (unsupported or too large)".to_string()),
        n => Some(format!("{n} pictures from the model were dropped (unsupported or too large)")),
    }
}

/// §14.3: `B (generated)` after the input's base name (a path or a URL's last segment), else
/// `Generated image`.
pub fn picture_name(input: Option<&str>) -> String {
    let input = input.unwrap_or_default();
    // A URL's host is no base name: only its path counts.
    let path = match input.split_once("://") {
        Some((_, rest)) => rest.split_once('/').map_or("", |(_, path)| path),
        None => input,
    };
    let path = path.split(['?', '#']).next().unwrap_or_default();
    let segment = path.trim_end_matches('/').rsplit('/').next().unwrap_or_default();
    match Path::new(segment).file_stem().and_then(|s| s.to_str()).map(str::trim) {
        Some(base) if !base.is_empty() => format!("{base} (generated)"),
        _ => GENERATED_IMAGE.to_string(),
    }
}

fn extension(media_type: &str) -> &'static str {
    match media_type {
        "image/jpeg" => "jpg",
        "image/webp" => "webp",
        "image/gif" => "gif",
        "video/mp4" => "mp4",
        "video/webm" => "webm",
        _ => "png",
    }
}

/// Create `dir/<name>.<ext>`, else `<name> 2.<ext>`, … — never replacing a file, never
/// following a link where the name lands. A write that fails part-way leaves no file behind.
fn write_free(dir: &Path, name: &str, ext: &str, bytes: &[u8]) -> Result<String, String> {
    for n in 1..=MAX_SUFFIX {
        let file = if n == 1 { format!("{name}.{ext}") } else { format!("{name} {n}.{ext}") };
        let path = dir.join(file);
        match std::fs::OpenOptions::new().write(true).create_new(true).open(&path) {
            Ok(mut out) => {
                if let Err(e) = out.write_all(bytes) {
                    drop(out);
                    let _ = std::fs::remove_file(&path);
                    return Err(format!("could not write '{}': {e}", path.display()));
                }
                return Ok(path.to_string_lossy().into_owned());
            }
            Err(e) if e.kind() == std::io::ErrorKind::AlreadyExists => continue,
            Err(e) => return Err(format!("could not write '{}': {e}", path.display())),
        }
    }
    Err(format!("no free name for '{name}' in '{}'", dir.display()))
}

impl Pictures {
    /// Write one round's kept pictures into `dir` (created if missing) under `name`.
    pub fn write(&mut self, dir: &Path, name: &str, images: Vec<ImageAttachment>, dropped: usize) {
        self.dropped += dropped;
        if images.is_empty() {
            return;
        }
        if let Err(e) = std::fs::create_dir_all(dir) {
            self.failures.push(format!("note: could not create '{}': {e}", dir.display()));
            return;
        }
        for image in images {
            let Ok(bytes) = crate::base64::decode(&image.data) else {
                self.dropped += 1;
                continue;
            };
            let size = clip_size::frame_size(&image.media_type, &bytes);
            // Only a video may go unmeasured: its frame size can sit past what the walk reads.
            let unmeasured_ok = image.media_type.starts_with("video/");
            if size.map_or(!unmeasured_ok, |(w, h)| too_large(w, h)) {
                self.dropped += 1;
                continue;
            }
            let kind = if is_clip_type(&image.media_type) { "clip" } else { "picture" };
            let (width, height) = (size.map(|s| s.0), size.map(|s| s.1));
            match write_free(dir, name, extension(&image.media_type), &bytes) {
                Ok(path) => self.written.push(PromptPicture { path, kind, media_type: image.media_type, width, height }),
                Err(e) => self.failures.push(format!("note: {e}")),
            }
        }
    }

    /// One round's pictures written off the runtime, then previewed inside `preview_root`.
    pub async fn keep(&mut self, dir: &str, name: String, reply: (Vec<ImageAttachment>, usize), preview_root: Option<&str>) {
        let dir = std::path::PathBuf::from(dir);
        let round = tokio::task::spawn_blocking(move || {
            let mut round = Pictures::default();
            round.write(&dir, &name, reply.0, reply.1);
            round
        })
        .await
        .unwrap_or_else(|e| Pictures { failures: vec![format!("note: writing the pictures failed: {e}")], ..Pictures::default() });
        if let Some(root) = preview_root.filter(|_| !round.written.is_empty()) {
            // A clip (a GIF too) previews its first frame through the CLI's ffmpeg frame grab.
            let paths: Vec<&str> = round.written.iter().map(|p| p.path.as_str()).collect();
            self.previews.append(Previews::render(&paths, root).await);
        }
        self.written.extend(round.written);
        self.dropped += round.dropped;
        self.failures.extend(round.failures);
    }

    /// The summary lines: one `wrote` per picture, the dropped warning, then the previews'.
    pub fn summary(&self, out: &mut String) {
        for p in &self.written {
            match (p.width, p.height) {
                (Some(w), Some(h)) => _ = write!(out, "\nwrote {} ({w}x{h})", p.path),
                _ => _ = write!(out, "\nwrote {}", p.path),
            }
        }
        for line in self.failures.iter().chain(dropped_line(self.dropped).as_ref()) {
            let _ = write!(out, "\n{line}");
        }
        for line in &self.previews.lines {
            let _ = write!(out, "\n{line}");
        }
    }
}

#[cfg(test)]
#[path = "pictures_tests.rs"]
mod tests;
