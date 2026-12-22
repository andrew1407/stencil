//! Replay the shared request → argv corpus (`common/fixtures/cli/argv.json`) through
//! `build_argv`. The .NET bot's `SharedArgvFixturesTests` replays the same file through its
//! `CliArgvBuilder`, so a drift between the two command lines reddens one of the suites.

use std::sync::LazyLock;

use serde_json::{Map, Value};
use stencil_mcp::args::{build_argv, with_no_clobber, EditParams};

mod common;
use common::walk::Walk;

static FIXTURES: LazyLock<Value> = LazyLock::new(|| {
    common::read_json(concat!(env!("CARGO_MANIFEST_DIR"), "/../common/fixtures/cli/argv.json"))
});

/// The neutral request as `stencil_edit` parameters; `layout` is the resolved path instead.
fn params_of(request: &Value) -> (EditParams, Option<String>) {
    let mut out = Map::new();
    for (key, value) in request.as_object().expect("request is an object") {
        let key = match key.as_str() {
            "layout" => continue,
            // The neutral {degrees, x, y} is `tilt` plus a `tilt_at` point.
            "tilt" => {
                out.insert("tilt".to_string(), value["degrees"].clone());
                if value.get("x").is_some() {
                    let at = serde_json::json!({ "x": value["x"], "y": value["y"] });
                    out.insert("tilt_at".to_string(), at);
                }
                continue;
            }
            "pageFit" => "page_fit",
            "pageAnchor" => "page_anchor",
            k => k,
        };
        out.insert(key.to_string(), value.clone());
    }
    let params = serde_json::from_value(Value::Object(out)).expect("request deserializes");
    (params, request["layout"].as_str().map(str::to_string))
}

fn check(case: &Value) {
    let (params, layout) = params_of(&case["request"]);
    let built = build_argv(&params, layout.as_deref());
    if let Some(refused) = case["refused"].as_str() {
        let err = built.expect_err("refused").to_string();
        assert!(err.contains(refused), "refusal {err:?} lacks {refused:?}");
        return;
    }
    let want: Vec<&str> =
        case["argv"].as_array().expect("argv").iter().map(|t| t.as_str().unwrap()).collect();
    let argv = built.expect("accepted");
    assert_eq!(argv, want);
    // The adapter's own switch sits just before the output and nowhere else.
    let guarded = with_no_clobber(argv);
    assert_eq!(guarded[guarded.len() - 2], "--no-clobber");
    assert_eq!(guarded.last().map(|t| t.as_ref()), want.last().copied());
}

fn main() {
    let mut walk = Walk::new();
    for case in FIXTURES["cases"].as_array().expect("cases") {
        let name = case["name"].as_str().expect("case name").to_string();
        walk.case(name, move || check(case));
    }
    walk.run()
}
