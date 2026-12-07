//! `source_site`: scrape a page and download the media matching the filters.

use schemars::JsonSchema;
use serde::Serialize;

use super::{ok_result, Refuse, Step};
use crate::args::ScrapeParams;
use crate::confine::Roots;
use crate::outcome::ScrapedFile;
use crate::pipeline;
use crate::server::wire::CallToolResult;

/// The `source_site` structured payload: the destination directory, the scraped page's host,
/// and every downloaded file — `ScrapedFile`'s `Serialize` shapes each `{path,width,height}`.
#[derive(Serialize, JsonSchema)]
pub struct ScrapePayload<'a> {
    dir: Option<&'a str>,
    host: Option<&'a str>,
    files: &'a [ScrapedFile],
}

/// The tool's whole body: guard the surface, place the directory inside the roots, run the
/// scrape, then report every file.
pub async fn run(roots: &Roots, mut params: ScrapeParams) -> Step<CallToolResult> {
    // Scraping only writes files locally: reject any other surface before the CLI runs.
    params.validate_surface().refuse()?;
    crate::args::build_scrape_argv(&params).refuse()?;
    let dir = params.output.clone().unwrap_or_else(|| ".".to_string());
    let (root, dir) = roots.place("output", &dir).refuse()?;
    params.output = Some(dir.to_string_lossy().into_owned());

    let root = root.to_string_lossy();
    let result = pipeline::run_scrape(&params, &root).await.refuse()?;

    // A human-readable summary: one line per file, then the count/host/dir tail.
    use std::fmt::Write;
    let host = result.host.as_deref().unwrap_or("the page");
    let mut summary = String::new();
    for file in &result.files {
        match (file.width, file.height) {
            (Some(w), Some(h)) => {
                let _ = writeln!(summary, "wrote {} ({w}x{h} px)", file.path);
            }
            _ => {
                let _ = writeln!(summary, "wrote {}", file.path);
            }
        }
    }
    let _ = write!(summary, "scraped {} file(s) from {host}", result.files.len());
    if let Some(dir) = &result.dir {
        let _ = write!(summary, " into {dir}");
    }

    let payload = ScrapePayload {
        dir: result.dir.as_deref(),
        host: result.host.as_deref(),
        files: &result.files,
    };
    Ok(ok_result(summary, payload)?)
}

#[cfg(test)]
mod tests {
    //! The scrape payload shape (pure) — the contract with a calling agent.

    use super::*;
    use serde_json::json;

    #[test]
    fn scrape_payload_shape_and_nulls() {
        let files = vec![
            ScrapedFile {
                path: "a.png".into(),
                width: Some(4),
                height: Some(8),
            },
            // Video has no measured dimensions.
            ScrapedFile {
                path: "b.mp4".into(),
                width: None,
                height: None,
            },
        ];
        let value = serde_json::to_value(ScrapePayload {
            dir: Some("/tmp/scrape"),
            host: Some("example.com"),
            files: &files,
        })
        .unwrap();

        assert_eq!(value["dir"], "/tmp/scrape");
        assert_eq!(value["host"], "example.com");
        assert_eq!(value["files"][0], json!({"path":"a.png","width":4,"height":8}));
        assert_eq!(value["files"][1], json!({"path":"b.mp4","width":null,"height":null}));

        // A scrape whose summary line was absent reports nulls, not missing keys.
        let bare = serde_json::to_value(ScrapePayload {
            dir: None,
            host: None,
            files: &[],
        })
        .unwrap();
        assert_eq!(bare, json!({"dir":null,"host":null,"files":[]}));
    }
}
