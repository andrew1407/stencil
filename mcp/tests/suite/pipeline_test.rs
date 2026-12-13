//! The tool summary an edit reports back (pure).
//!
//! `EditResult::summary` is the head of every `stencil_edit` reply. Its first line is the
//! CLI's own `wrote {path} ({w}x{h})` contract — the string calling agents and this repo's
//! other CLI wrappers key off — followed by one line per collaboration-server delivery.

use stencil_mcp::outcome::Remote;
use stencil_mcp::pipeline::EditResult;

fn result(path: &str, size: (u32, u32), remotes: Vec<Remote>) -> EditResult {
    EditResult { path: path.into(), width: Some(size.0), height: Some(size.1), remotes }
}

/// The write line is exactly the CLI's success line — no trailing newline, the path verbatim
/// (prose, not a shell command) — then one line per delivery in the order the CLI printed them,
/// each with its own dimensions: a server may hold a differently-sized render.
#[test]
fn a_summary_is_the_cli_wrote_line_then_one_line_per_delivery_in_order() {
    let updated = |id: &str, width, height| Remote::Updated { id: id.into(), width, height };
    let created = |name: &str, id: &str| Remote::Created { name: name.into(), id: id.into() };
    let cases = [
        (result("/tmp/out.png", (800, 600), vec![]), "wrote /tmp/out.png (800x600)"),
        (result("/tmp/my shot (final).png", (4, 4), vec![]), "wrote /tmp/my shot (final).png (4x4)"),
        (
            result("/tmp/out.png", (800, 600), vec![updated("p_abc", 800, 600)]),
            "wrote /tmp/out.png (800x600)\n↑ server: updated project p_abc (800x600)",
        ),
        (
            result("/tmp/out.png", (800, 600), vec![created("My Shot", "p_new")]),
            "wrote /tmp/out.png (800x600)\n↑ server: created project \"My Shot\" (p_new)",
        ),
        (
            result("out.webp", (1920, 1080), vec![updated("p_one", 10, 20), created("Second", "p_two")]),
            "wrote out.webp (1920x1080)\n↑ server: updated project p_one (10x20)\n\
             ↑ server: created project \"Second\" (p_two)",
        ),
    ];
    for (result, summary) in cases {
        assert_eq!(result.summary(), summary);
    }
}
