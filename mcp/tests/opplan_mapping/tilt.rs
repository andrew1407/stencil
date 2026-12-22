//! Folding `tilt` actions into the one CLI run: the CLI tilts last, so tilts about one pivot add
//! up, only a centre tilt may come before a rotate, and none before a crop or a layout.

use stencil_mcp::args::build_argv;
use stencil_mcp::plan::{to_edit_requests, OpPlanError};

use crate::common::plan_of;

fn argv_of(actions: &str) -> Result<Vec<String>, OpPlanError> {
    let plan = plan_of(&format!(r#"{{"reply":"x","actions":[{actions}]}}"#));
    let requests = to_edit_requests(&plan, Some("a.png"), "out", &mut Vec::new())?;
    let argv = build_argv(&requests[0].params, None).unwrap();
    Ok(argv[2..argv.len() - 1].iter().map(|t| t.to_string()).collect())
}

#[test]
fn a_tilt_rides_after_the_rotate_with_its_pivot() {
    let argv = argv_of(
        r#"{"op":"rotate","dir":"left","times":1},{"op":"tilt","degrees":-30,"x":120,"y":80.5}"#,
    )
    .unwrap();
    assert_eq!(
        argv,
        ["-r", "-1", "--tilt", "-30", "--tilt-at", "120,80.5", "--layout-frame", "source"]
    );
    assert_eq!(argv_of(r#"{"op":"tilt","degrees":7.5}"#).unwrap(), ["--tilt", "7.5"]);
}

#[test]
fn tilts_about_one_pivot_add_up_within_a_full_turn() {
    let centre = argv_of(r#"{"op":"tilt","degrees":200},{"op":"tilt","degrees":250}"#).unwrap();
    assert_eq!(centre, ["--tilt", "90"]);
    let pivot = r#"{"op":"tilt","degrees":5,"x":1,"y":2},{"op":"tilt","degrees":2.5,"x":1,"y":2}"#;
    assert_eq!(
        argv_of(pivot).unwrap(),
        ["--tilt", "7.5", "--tilt-at", "1,2", "--layout-frame", "source"]
    );
}

#[test]
fn a_centre_tilt_commutes_with_a_later_rotate() {
    let argv = argv_of(r#"{"op":"tilt","degrees":10},{"op":"rotate","dir":"right","times":1}"#)
        .unwrap();
    assert_eq!(argv, ["-r", "1", "--tilt", "10"]);
}

#[test]
fn a_layout_before_the_tilt_turns_with_it() {
    let plan = plan_of(
        r#"{"reply":"x","actions":[
           {"op":"layout","lines":[{"points":[{"x":1,"y":2},{"x":3,"y":4}]}]},
           {"op":"tilt","degrees":10}]}"#,
    );
    let requests = to_edit_requests(&plan, Some("a.png"), "out", &mut Vec::new()).unwrap();
    let params = &requests[0].params;
    assert_eq!(params.tilt, Some(10.0));
    assert!(params.layout.is_some());
    assert_eq!(params.layout_frame.as_deref(), Some("source"));
}

#[test]
fn a_pivot_after_a_crop_rides_in_the_frame_the_model_saw() {
    // The CLI maps a source-frame --tilt-at through its own crop (llm-contract §1).
    let argv =
        argv_of(r#"{"op":"crop","spec":{"x1":"10%"}},{"op":"tilt","degrees":4,"x":50,"y":60}"#)
            .unwrap();
    assert_eq!(
        argv,
        ["-c", "x1=10%", "--tilt", "4", "--tilt-at", "50,60", "--layout-frame", "source"]
    );
}

#[test]
fn what_one_run_cannot_order_is_refused() {
    let unsupported = |actions: &str| match argv_of(actions) {
        Err(OpPlanError::Unsupported(detail)) => detail,
        other => panic!("{actions} was not refused: {other:?}"),
    };
    let pivots = unsupported(r#"{"op":"tilt","degrees":5},{"op":"tilt","degrees":5,"x":1,"y":2}"#);
    assert!(pivots.contains("different pivots"), "{pivots}");
    let rotate = unsupported(
        r#"{"op":"tilt","degrees":5,"x":1,"y":2},{"op":"rotate","dir":"right","times":1}"#,
    );
    assert!(rotate.contains("a rotate after a tilt about a pixel"), "{rotate}");
    let crop =
        unsupported(r#"{"op":"tilt","degrees":5,"x":1,"y":2},{"op":"crop","spec":{"x1":"5%"}}"#);
    assert!(crop.contains("a crop after a tilt"), "{crop}");
    let centre_crop = unsupported(r#"{"op":"tilt","degrees":5},{"op":"crop","spec":{"x1":"5%"}}"#);
    assert!(centre_crop.contains("a crop after a tilt"), "{centre_crop}");
    let layout = unsupported(
        r#"{"op":"tilt","degrees":5},{"op":"layout","lines":[{"points":[{"x":1,"y":2},{"x":3,"y":4}]}]}"#,
    );
    assert!(layout.contains("a layout after a tilt"), "{layout}");
    // An empty layout only clears the lines: there are none for the tilt to turn.
    assert!(argv_of(r#"{"op":"tilt","degrees":5},{"op":"layout","lines":[]}"#).is_ok());
}
