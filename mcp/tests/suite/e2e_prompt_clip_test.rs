//! §14.6 through the real CLI: a reply's MP4 and GIF clips are written as they came, listed as
//! clips with their frame sizes, and each previews its first frame (by the CLI's ffmpeg, which reads
//! a GIF as a video).
//! Self-skips without the CLI or an ffmpeg to make the MP4 with.

use crate::common;
use common::e2e::cli_present;
use common::llm::{prompt_params, summary_and_payload, SequenceTransport};

use base64::Engine;
use stencil_mcp::config::Config;
use stencil_mcp::server::run_prompt;

const GIF_1X1: &str = "R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==";

/// A one-second 160x120 MP4, or `None` when no ffmpeg runs here.
fn make_mp4(dir: &std::path::Path) -> Option<Vec<u8>> {
    let out = dir.join("clip.mp4");
    let status = std::process::Command::new("ffmpeg")
        .args(["-loglevel", "error", "-y", "-f", "lavfi", "-i", "testsrc=size=160x120:rate=10", "-t", "1"])
        .args(["-pix_fmt", "yuv420p"])
        .arg(&out)
        .status()
        .ok()?;
    status.success().then(|| std::fs::read(&out).ok()).flatten()
}

#[tokio::test]
async fn a_clipped_reply_writes_its_clips_and_previews_each_first_frame() {
    let scratch = tempfile::tempdir().unwrap();
    if !cli_present() {
        return;
    }
    let Some(mp4) = make_mp4(scratch.path()) else {
        eprintln!("skipping: no ffmpeg to make a clip with");
        return;
    };
    let dir = tempfile::tempdir().unwrap();
    let mp4 = base64::engine::general_purpose::STANDARD.encode(mp4);
    let transport = SequenceTransport::bodies(&[serde_json::json!({
        "message": { "content": "Two clips.", "images": [mp4, GIF_1X1] }
    })]);
    let mut params = prompt_params("animate a cat", &dir.path().to_string_lossy());
    params.preview = true;

    let result = run_prompt(&Config::default(), transport, params).await.unwrap();

    let (summary, payload) = summary_and_payload(&result);
    let listed = payload["pictures"].as_array().expect("pictures listed");
    let mp4_path = listed[0]["path"].as_str().unwrap();
    assert!(mp4_path.ends_with("Generated image.mp4"), "{mp4_path}");
    assert_eq!(
        (&listed[0]["kind"], &listed[0]["mediaType"], &listed[0]["width"], &listed[0]["height"]),
        (&"clip".into(), &"video/mp4".into(), &160.into(), &120.into())
    );
    assert!(listed[1]["path"].as_str().unwrap().ends_with("Generated image.gif"));
    assert_eq!((&listed[1]["kind"], &listed[1]["width"]), (&"clip".into(), &1.into()));
    assert!(summary.contains("Generated image.gif (1x1) attached"), "{summary}");
    let wire = serde_json::to_value(&result).unwrap();
    let images: Vec<_> = wire["content"].as_array().unwrap().iter().filter(|c| c["type"] == "image").collect();
    assert_eq!(images.len(), 2, "the MP4's and the GIF's first frames preview: {summary}");
}
