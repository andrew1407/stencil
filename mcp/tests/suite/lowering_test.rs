//! The §13 entry as ONE table: an op the prompt promises is an op this surface can run,
//! because the entry that carries its bullet carries the fold that executes it.

use crate::common;

use stencil_mcp::plan::fold::Fold;
use stencil_mcp::registry::{descriptor, op_registry};

/// What an op's own action does to the run: it lands in the fold, it is refused as one this
/// surface cannot run, or (§2.1 `image`/`save`, which split the plan) it rides no run at all.
#[derive(Debug, PartialEq)]
enum Own {
    Lands,
    Refused,
    Nothing,
}

const SAMPLES: [(&str, &str, Own); 12] = [
    ("crop", r#"{"op":"crop","spec":{"x1":"10%"}}"#, Own::Lands),
    ("rotate", r#"{"op":"rotate","dir":"right","times":1}"#, Own::Lands),
    ("tilt", r#"{"op":"tilt","degrees":7.5}"#, Own::Lands),
    ("filter", r#"{"op":"filter","mode":"sepia"}"#, Own::Lands),
    ("layout", r#"{"op":"layout","lines":[{"points":[{"x":1,"y":2},{"x":3,"y":4}]}]}"#, Own::Lands),
    ("formula", r#"{"op":"formula","axis":"x","expr":"x*2"}"#, Own::Refused),
    ("page", r#"{"op":"page","format":"b5"}"#, Own::Lands),
    ("pageFit", r#"{"op":"pageFit","fit":"fitPortrait"}"#, Own::Lands),
    ("blank", r#"{"op":"blank","color":"white"}"#, Own::Lands),
    ("frame", r#"{"op":"frame","index":24}"#, Own::Lands),
    ("image", r#"{"op":"image","index":1}"#, Own::Nothing),
    ("save", r#"{"op":"save","name":"shot"}"#, Own::Nothing),
];

/// Every field a fold can set, so an untouched one compares equal to the default.
fn shape(fold: &Fold) -> String {
    format!(
        "{:?}",
        (&fold.crop, fold.quarters, fold.tilt, &fold.filter, fold.lines.len(), fold.blank.is_some(),
         fold.page.is_some(), &fold.page_fit, &fold.page_anchor, fold.frame)
    )
}

/// An op is promised and RUN off one entry: the fold its entry carries is the one that takes
/// its own action, and every other entry's fold leaves that action alone.
#[test]
fn every_registered_op_is_paired_with_the_lowering_of_its_own_action() {
    let untouched = shape(&Fold::default());
    for op in op_registry() {
        let (_, sample, own) = SAMPLES
            .iter()
            .find(|(name, ..)| *name == op.name)
            .unwrap_or_else(|| panic!("{} has no sample action here", op.name));
        let plan = common::plan_of(&format!(r#"{{"reply":"","actions":[{sample}]}}"#));
        let mut fold = Fold::default();
        let outcome = match (op.lower)(&plan.actions[0], &mut fold) {
            Err(_) => Own::Refused,
            Ok(()) if shape(&fold) == untouched => Own::Nothing,
            Ok(()) => Own::Lands,
        };
        assert_eq!(&outcome, own, "{}'s lowering on its own action", op.name);

        for other in op_registry().iter().filter(|other| other.name != op.name) {
            let mut fold = Fold::default();
            let ignored = (other.lower)(&plan.actions[0], &mut fold).is_ok();
            assert!(ignored && shape(&fold) == untouched, "{}'s lowering took a {} action", other.name, op.name);
        }
    }
}

/// §2/§3: a line's `pointColor` rides onto the run's layout, a later `layout` replaces the
/// lines an earlier one drew, and an empty `lines` clears them.
#[test]
fn the_last_layout_wins_with_its_point_colours_and_an_empty_one_clears() {
    let first = r##"{"points":[{"x":1,"y":2},{"x":3,"y":4}],"pointColor":"#ff0000"}"##;
    let second = r#"{"points":[{"x":5,"y":6},{"x":7,"y":8}]}"#;
    let plan = common::plan_of(&format!(
        r#"{{"reply":"","actions":[{{"op":"layout","lines":[{first}]}},{{"op":"layout","lines":[{second}]}},{{"op":"layout","lines":[]}}]}}"#
    ));
    let lower = descriptor("layout").expect("layout is active").lower;
    let mut fold = Fold::default();
    lower(&plan.actions[0], &mut fold).unwrap();
    assert_eq!(fold.lines[0].point_color.as_deref(), Some("#ff0000"));
    lower(&plan.actions[1], &mut fold).unwrap();
    assert_eq!(fold.lines.len(), 1, "the second layout replaces the first");
    assert_eq!(fold.lines[0].points[0].x, 5.0);
    lower(&plan.actions[2], &mut fold).unwrap();
    assert!(fold.lines.is_empty(), "an empty lines array clears the lines");
}
