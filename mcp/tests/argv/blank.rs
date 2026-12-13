//! `blank` page names → argv; dims, colours and their refusals are the shared corpus
//! (`common/fixtures/cli/argv.json`).
use crate::common::args::params;

use serde_json::json;
use stencil_mcp::args::build_argv;

#[test]
fn blank_unknown_page_name_is_rejected() {
    // The CLI silently skips an unrecognized --blank token (it would become a positional
    // output and the blank would come out A4), so the server must reject it up front.
    for bad in ["Letter", "legal", "A11", "A01", "D4", "custom", " A4 ", ""] {
        let p = params(json!({ "blank": { "page": bad }, "output": "page.png" }));
        let err = build_argv(&p, None).unwrap_err().to_string();
        assert!(err.contains("not a known page format"), "{bad:?} got: {err}");
    }
}

#[test]
fn blank_page_names_accepted_case_insensitively() {
    for good in ["A0", "a4", "b10", "C7", "c10"] {
        let p = params(json!({ "blank": { "page": good }, "output": "page.png" }));
        assert_eq!(
            build_argv(&p, None).unwrap(),
            ["--blank", good, "page.png"],
            "page name {good:?} should be accepted"
        );
    }
}
