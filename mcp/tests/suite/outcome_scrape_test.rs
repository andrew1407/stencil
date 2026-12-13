//! Parsing a source-site scrape's multi-file stderr, against the CLI's golden fixtures.

use stencil_mcp::outcome::{extract_errors, parse_scraped};

#[test]
fn wrote_line_without_parenthetical_is_all_path() {
    // "…or the rest of the line if no ' ('."
    let s = parse_scraped("wrote out/plain.png\n");
    assert_eq!(s.files.len(), 1);
    assert_eq!(s.files[0].path, "out/plain.png");
    assert_eq!((s.files[0].width, s.files[0].height), (None, None));
}

#[test]
fn per_item_error_lines_do_not_become_files() {
    let stderr = "wrote out/a.png (10x10 px · source x.test)\n\
                  error: could not fetch https://x.test/b.png (timeout)\n\
                  scraped 1 file(s) from x.test into out";
    let s = parse_scraped(stderr);
    assert_eq!(s.files.len(), 1);
    assert_eq!(s.files[0].path, "out/a.png");
}

#[test]
fn no_summary_leaves_dir_and_host_none() {
    let s = parse_scraped("wrote out/a.png (10x10 px · source x.test)\n");
    assert_eq!(s.dir, None);
    assert_eq!(s.host, None);
    assert_eq!(s.files.len(), 1);
}

/// The shared golden fixtures the CLI must reproduce and this parser must consume.
#[test]
fn parse_scraped_reproduces_the_golden_fixtures() {
    let raw = std::fs::read_to_string(concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../common/fixtures/cli/scrape.json"
    ))
    .expect("read shared scrape fixtures");
    let doc: serde_json::Value = serde_json::from_str(&raw).expect("valid fixtures json");

    for case in doc["cases"].as_array().expect("cases[]") {
        let name = case["name"].as_str().unwrap();
        let stderr = case["stderr"].as_str().unwrap();
        let s = parse_scraped(stderr);

        // dir / host (both null in the error case).
        assert_eq!(s.dir.as_deref(), case["dir"].as_str(), "dir in {name}");
        assert_eq!(s.host.as_deref(), case["host"].as_str(), "host in {name}");

        // files[] — path + (possibly null) dims.
        let want = case["files"].as_array().unwrap();
        assert_eq!(s.files.len(), want.len(), "file count in {name}");
        for (got, want) in s.files.iter().zip(want) {
            assert_eq!(got.path, want["path"].as_str().unwrap(), "path in {name}");
            assert_eq!(
                got.width.map(u64::from),
                want["width"].as_u64(),
                "width in {name}"
            );
            assert_eq!(
                got.height.map(u64::from),
                want["height"].as_u64(),
                "height in {name}"
            );
        }

        // error — reuse extract_errors, as the pipeline does for the failure path. The
        // fixture stores the message without the `error: ` prefix the CLI prints.
        if let Some(err) = case["error"].as_str() {
            assert_eq!(extract_errors(stderr), format!("error: {err}"), "error in {name}");
        }
    }
}
