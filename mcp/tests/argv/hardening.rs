//! Argv hardening (SECURITY): nothing a caller supplies becomes a flag or an extra token.
use crate::common::args::params;

use serde_json::json;
use stencil_mcp::args::build_argv;

// ── argv-hardening / SECURITY regressions ──
// argv is an array, never a shell line: the one vector left is flag injection via `output`.
// The dash-leading outputs, hostile values and inert inputs are the shared corpus
// (`common/fixtures/cli/argv.json`); the server URLs, which the bot never builds, stay here.

#[test]
fn non_http_server_and_remote_pass_through_as_single_inert_tokens() {
    // Same contract for the collaboration-server URLs: no scheme validation in the builder
    // (the CLI validates downstream). Pin that each rides as a single argv token.
    let p = params(json!({
        "server": "file:///etc/passwd", "input": "Proj",
        "remote": "gopher://169.254.169.254/", "remote_name": "X", "output": "out.png"
    }));
    let argv = build_argv(&p, None).unwrap();
    let s = argv.iter().position(|a| a == "--server").unwrap();
    assert_eq!(argv[s + 1], "file:///etc/passwd");
    let r = argv.iter().position(|a| a == "--remote").unwrap();
    assert_eq!(argv[r + 1], "gopher://169.254.169.254/");
}
