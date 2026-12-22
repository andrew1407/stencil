//! Folding one action into the single CLI run its plan collapses to — the second half of a
//! §13 registry entry. [`crate::registry::OpDescriptor`] pairs each fold with the op whose
//! bullet the prompt carried and whose action core checked.
//!
//! Handed an action it was not registered for, a fold does nothing.

use crate::layout::Line;

use super::{Action, Dir, FilterMode, FormulaOp, OpPlanError, PageSize};

/// One fold: the registered action, folded into the run being accumulated.
pub type Lower = fn(&Action, &mut Fold) -> Result<(), OpPlanError>;

/// The CLI run taking shape: the pipeline order is fixed (source → frame → crop → rotate
/// → tilt → filter → layout), so rotations sum, and the last layout and the last filter win.
#[derive(Default)]
pub struct Fold {
    pub crop: Option<String>,
    pub quarters: i64,
    /// Degrees and the pivot (`None` = the centre) of the one tilt the run applies last.
    pub tilt: Option<(f64, Option<(f64, f64)>)>,
    pub filter: Option<String>,
    pub lines: Vec<Line>,
    pub blank: Option<(String, Option<PageSize>)>,
    pub page: Option<PageSize>,
    pub page_fit: Option<String>,
    pub page_anchor: Option<String>,
    pub frame: Option<u32>,
}

pub fn crop(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Crop { x1, x2, y1, y2, aspect } = action else {
        return Ok(());
    };
    if fold.tilt.is_some() {
        return Err(OpPlanError::Unsupported(
            "a crop after a tilt cannot ride one CLI run — the CLI crops before it tilts; \
             crop first"
                .to_string(),
        ));
    }
    if fold.crop.is_some() {
        return Err(OpPlanError::Unsupported(
            "two crop actions cannot be combined into one CLI run — use one \
             crop per image/variant"
                .to_string(),
        ));
    }
    let spec = [("x1", x1), ("x2", x2), ("y1", y1), ("y2", y2), ("aspect", aspect)]
        .iter()
        .filter_map(|(name, edge)| edge.as_ref().map(|v| format!("{name}={v}")))
        .collect::<Vec<_>>()
        .join(" ");
    fold.crop = Some(spec);
    Ok(())
}

pub fn rotate(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Rotate { dir, times } = action else {
        return Ok(());
    };
    after_tilt("rotate", fold)?;
    // CLI `-r n` is n quarter-turns clockwise; `right` is clockwise.
    fold.quarters += match dir {
        Dir::Right => i64::from(*times),
        Dir::Left => -i64::from(*times),
    };
    Ok(())
}

/// The CLI tilts after its rotate. A centre tilt commutes with a quarter turn (it keeps a zero
/// shift), a pivoted one does not.
fn after_tilt(op: &str, fold: &Fold) -> Result<(), OpPlanError> {
    if matches!(fold.tilt, Some((_, Some(_)))) {
        return Err(OpPlanError::Unsupported(format!(
            "a {op} after a tilt about a pixel cannot ride one CLI run — tilt last, or \
             about the centre"
        )));
    }
    Ok(())
}

/// Tilts about one pivot compose by adding their angles, kept within the CLI's ±360.
pub fn tilt(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Tilt { degrees, at } = action else {
        return Ok(());
    };
    fold.tilt = match fold.tilt {
        None => Some((*degrees, *at)),
        Some((sum, pivot)) if pivot == *at => Some(((sum + degrees) % 360.0, pivot)),
        Some(_) => {
            return Err(OpPlanError::Unsupported(
                "two tilts about different pivots cannot be combined into one CLI run"
                    .to_string(),
            ))
        }
    };
    Ok(())
}

pub fn filter(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Filter { mode, tint } = action else {
        return Ok(());
    };
    fold.filter = match mode {
        FilterMode::None => None,
        FilterMode::Bw => Some("bw".to_string()),
        FilterMode::Sepia => Some("sepia".to_string()),
        FilterMode::Invert => Some("invert".to_string()),
        FilterMode::Contour => Some("contour".to_string()),
        // `custom` ⇒ pass the tint color as the CLI --filter value.
        FilterMode::Custom => tint.clone(),
    };
    Ok(())
}

pub fn layout(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    if let Action::Layout { lines } = action {
        // The CLI lands its layout before the tilt, which turns the lines and stops at them.
        if fold.tilt.is_some() && !lines.is_empty() {
            return Err(OpPlanError::Unsupported(
                "a layout after a tilt cannot ride one CLI run — the CLI turns its lines with \
                 the tilt; draw the layout first"
                    .to_string(),
            ));
        }
        // §2: a layout sets the drawn lines to exactly its own; an empty one clears them.
        fold.lines = lines.clone();
    }
    Ok(())
}

pub fn formula(action: &Action, _fold: &mut Fold) -> Result<(), OpPlanError> {
    // The clear/disable forms are inert — `to_edit_requests` already noted them.
    if !matches!(action, Action::Formula(FormulaOp::Set { .. })) {
        return Ok(());
    }
    Err(OpPlanError::Unsupported(
        "the `formula` op cannot run headlessly here — the stencil CLI has no \
         formula flag (use the browser or desktop editor for formulas)"
            .to_string(),
    ))
}

pub fn page(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    if let Action::Page { size } = action {
        fold.page = Some(size.clone());
    }
    Ok(())
}

/// The last fit wins, and an anchor-less one keeps the anchor an earlier one named.
pub fn page_fit(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    if let Action::PageFit { fit, anchor } = action {
        fold.page_fit = Some(fit.clone());
        if anchor.is_some() {
            fold.page_anchor = anchor.clone();
        }
    }
    Ok(())
}

pub fn blank(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Blank { color, format, dims_cm } = action else {
        return Ok(());
    };
    // §2: the blank's own explicit cm dims override its format.
    let own = dims_cm
        .map(|(width, height)| PageSize::Cm { width, height })
        .or_else(|| format.clone().map(PageSize::Format));
    fold.blank = Some((color.clone(), own));
    Ok(())
}

pub fn frame(action: &Action, fold: &mut Fold) -> Result<(), OpPlanError> {
    let Action::Frame { indices } = action else {
        return Ok(());
    };
    if indices.len() != 1 {
        return Err(OpPlanError::Unsupported(
            "multiple frame indices cannot be combined into one CLI run — ask \
             for one frame, or one variant per frame"
                .to_string(),
        ));
    }
    if fold.frame.is_some() {
        return Err(OpPlanError::Unsupported(
            "two frame actions cannot be combined into one CLI run".to_string(),
        ));
    }
    fold.frame = Some(indices[0]);
    Ok(())
}

/// §2.1 ops never reach a single run: `to_edit_requests` splits the plan at each `image`
/// switch and turns every `save` into its own `.stencil` write.
pub fn split(_action: &Action, _fold: &mut Fold) -> Result<(), OpPlanError> {
    Ok(())
}
