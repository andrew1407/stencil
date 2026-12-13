//! The project write line (`wrote … (project)`); the `wrote`, server-delivery and `error:`
//! grammar is walked from the shared corpus by `tests/fixtures_test.rs`.

use stencil_mcp::outcome::{parse_wrote, parse_wrote_project};

/// §2.1 `save`: a `.stencil` bundle is a document, so the CLI reports it without dims —
/// the pixel parser skips that line and the project parser takes it.
#[test]
fn parses_the_project_write_line() {
    let stderr = "  ___ stencil banner ___\nwrote /tmp/portrait 1.stencil (project)\n";
    assert_eq!(
        parse_wrote_project(stderr).as_deref(),
        Some("/tmp/portrait 1.stencil")
    );
    assert!(parse_wrote(stderr).is_none(), "no dimensions to report");
    assert!(parse_wrote_project("wrote /tmp/out.png (800x600)\n").is_none());
}
