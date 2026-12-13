//! Parameter → argv mapping beyond the shared corpus (`common/fixtures/cli/argv.json`,
//! walked by `tests/argv_fixtures_test.rs`): the layout frame, crop edges and the `surface` override.
use crate::common;
use common::args::params;

use serde_json::json;
use stencil_mcp::args::build_argv;
use stencil_mcp::config::Surface;

#[test]
fn layout_frame_flag_rides_with_the_layout_only() {
    // Unset unless the caller (or the op-plan executor) names a frame…
    assert_eq!(params(json!({ "input": "a.png", "output": "out.png" })).layout_frame, None);
    // …and a named one is emitted right after -l.
    let p = params(json!({ "input": "a.png", "output": "out.png", "layout_frame": "source" }));
    assert_eq!(
        build_argv(&p, Some("/tmp/layout.json")).unwrap(),
        ["-i", "a.png", "-l", "/tmp/layout.json", "--layout-frame", "source", "out.png"]
    );
    // Without a layout path the flag is meaningless and omitted.
    assert_eq!(build_argv(&p, None).unwrap(), ["-i", "a.png", "out.png"]);
}

#[test]
fn crop_object_renders_to_spec() {
    let p = params(json!({
        "input": "a.png",
        "crop": { "x1": "10%", "x2": "-10%", "y2": "200px" },
        "output": "out.png"
    }));
    let argv = build_argv(&p, None).unwrap();
    let i = argv.iter().position(|a| a == "-c").unwrap();
    assert_eq!(argv[i + 1], "x1=10% x2=-10% y2=200px");
}

#[test]
fn surface_defaults_when_omitted() {
    let p = params(json!({ "input": "a.png", "output": "out.png" }));
    let default = [Surface::Cli];
    assert_eq!(p.resolve_surfaces(&default).unwrap(), vec![Surface::Cli]);
}

#[test]
fn surface_single_string_override() {
    let p = params(json!({ "input": "a.png", "output": "out.png", "surface": "browser" }));
    assert_eq!(
        p.resolve_surfaces(&[Surface::Cli]).unwrap(),
        vec![Surface::Cli, Surface::Browser]
    );
}

#[test]
fn surface_list_override() {
    let p = params(json!({
        "input": "a.png", "output": "out.png", "surface": ["desktop", "browser"]
    }));
    assert_eq!(
        p.resolve_surfaces(&[Surface::Cli]).unwrap(),
        vec![Surface::Cli, Surface::Desktop, Surface::Browser]
    );
}

#[test]
fn surface_bad_token_errors() {
    let p = params(json!({ "input": "a.png", "output": "out.png", "surface": "nope" }));
    assert!(p.resolve_surfaces(&[Surface::Cli]).is_err());
}

/// An anchor the table lacks is refused even with no page fit (the corpus pins the rest).
#[test]
fn an_unknown_anchor_is_refused_without_a_page_fit() {
    let anchor = params(json!({ "input": "a.png", "page_anchor": "middle", "output": "o.png" }));
    assert!(build_argv(&anchor, None).unwrap_err().to_string().contains("`page_anchor` \"middle\""));
}
