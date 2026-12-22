//! The typed normalizers (contract §2–§3): one checked, normalized action object from core's
//! `--plan-check` result → an [`Action`], every key already validated and defaulted there.

use serde_json::Value;

use crate::layout::Line;

use super::result::JsonObject;
use super::{Action, Axis, Dir, FilterMode, FormulaOp, OpPlanError, PageSize};

/// Written in core's §1 form, as `--plan-check` words an `E_ACTION`.
fn fail(op: &str, detail: impl Into<String>) -> OpPlanError {
    let message = format!("Invalid {op} action: {}", detail.into());
    OpPlanError::Action { op: op.to_string(), message }
}

fn str_of<'a>(v: &'a JsonObject, key: &str) -> Option<&'a str> {
    v.get(key).and_then(Value::as_str)
}

fn owned(v: &JsonObject, key: &str) -> Option<String> {
    str_of(v, key).map(str::to_string)
}

fn num_of(v: &JsonObject, key: &str) -> Option<f64> {
    v.get(key).and_then(Value::as_f64)
}

/// A validated non-negative integer as `u32`; `None` past `u32::MAX`.
fn u32_of(v: &Value) -> Option<u32> {
    v.as_f64()
        .filter(|f| f.fract() == 0.0 && *f >= 0.0 && *f <= f64::from(u32::MAX))
        .map(|f| f as u32)
}

/// A key core's check guarantees; its absence is a registry/normalizer mismatch.
fn need<T>(op: &str, key: &str, value: Option<T>) -> Result<T, OpPlanError> {
    value.ok_or_else(|| fail(op, format!("\"{key}\" is required")))
}

fn need_u32(op: &str, key: &str, value: Option<&Value>) -> Result<u32, OpPlanError> {
    value
        .and_then(u32_of)
        .ok_or_else(|| fail(op, format!("\"{key}\" is out of range")))
}

/// The registry's `onlyWith` keeps `anchor` beside a `place*` fit; absent keeps the current one.
fn page_fit(op: &str, v: &JsonObject) -> Result<Action, OpPlanError> {
    Ok(Action::PageFit { fit: need(op, "fit", owned(v, "fit"))?, anchor: owned(v, "anchor") })
}

fn rotate(op: &str, v: &JsonObject) -> Result<Action, OpPlanError> {
    let dir = match need(op, "dir", str_of(v, "dir"))? {
        "left" => Dir::Left,
        _ => Dir::Right,
    };
    Ok(Action::Rotate { dir, times: need(op, "times", num_of(v, "times"))? as u32 })
}

/// The registry's `together` keeps x and y paired; neither is the centre.
fn tilt(op: &str, v: &JsonObject) -> Result<Action, OpPlanError> {
    let degrees = need(op, "degrees", num_of(v, "degrees"))?;
    Ok(Action::Tilt { degrees, at: num_of(v, "x").zip(num_of(v, "y")) })
}

pub(super) fn lower(v: &JsonObject) -> Result<Action, OpPlanError> {
    let op = str_of(v, "op").unwrap_or_default();
    Ok(match op {
        "crop" => {
            let spec = v.get("spec").and_then(Value::as_object).cloned().unwrap_or_default();
            Action::Crop {
                x1: owned(&spec, "x1"),
                x2: owned(&spec, "x2"),
                y1: owned(&spec, "y1"),
                y2: owned(&spec, "y2"),
                aspect: owned(&spec, "aspect"),
            }
        }
        "rotate" => rotate(op, v)?,
        "tilt" => tilt(op, v)?,
        "filter" => Action::Filter {
            mode: match need(op, "mode", str_of(v, "mode"))? {
                "none" => FilterMode::None,
                "bw" => FilterMode::Bw,
                "sepia" => FilterMode::Sepia,
                "invert" => FilterMode::Invert,
                "contour" => FilterMode::Contour,
                _ => FilterMode::Custom,
            },
            tint: owned(v, "tint"),
        },
        // The normalized lines carry only the registry's line fields, `pointColor` among them.
        "layout" => Action::Layout {
            lines: serde_json::from_value::<Vec<Line>>(
                v.get("lines").cloned().unwrap_or(Value::Null),
            )
            .map_err(|e| fail(op, e.to_string()))?,
        },
        "formula" => Action::Formula(match v.get("enabled").and_then(Value::as_bool) {
            Some(enabled) => FormulaOp::Enable(enabled),
            None => {
                let axis = match need(op, "axis", str_of(v, "axis"))? {
                    "x" => Axis::X,
                    _ => Axis::Y,
                };
                let expr = need(op, "expr", str_of(v, "expr"))?;
                // §2: an empty (or whitespace) expr clears that axis.
                if expr.trim().is_empty() {
                    FormulaOp::Clear { axis }
                } else {
                    FormulaOp::Set {
                        axis,
                        expr: expr.to_string(),
                    }
                }
            }
        }),
        "page" => Action::Page {
            size: match owned(v, "format") {
                Some(format) => PageSize::Format(format),
                None => PageSize::Cm {
                    width: need(op, "width", num_of(v, "width"))?,
                    height: need(op, "height", num_of(v, "height"))?,
                },
            },
        },
        "pageFit" => page_fit(op, v)?,
        "blank" => Action::Blank {
            color: need(op, "color", owned(v, "color"))?,
            format: owned(v, "format"),
            dims_cm: num_of(v, "width").zip(num_of(v, "height")),
        },
        "frame" => Action::Frame {
            indices: match v.get("indices").and_then(Value::as_array) {
                Some(list) => list
                    .iter()
                    .map(|i| need_u32(op, "indices", Some(i)))
                    .collect::<Result<Vec<_>, _>>()?,
                None => vec![need_u32(op, "index", v.get("index"))?],
            },
        },
        "image" => Action::Image {
            index: need_u32(op, "index", v.get("index"))?,
        },
        // `path` arrives trimmed (registry `trim`); empty after trim ≡ absent.
        "save" => Action::Save {
            name: owned(v, "name"),
            path: owned(v, "path").filter(|p| !p.is_empty()),
        },
        // A checked op without a normalizer arm is a wiring mistake — fail loudly
        // (the registry cross-check test catches this before it ships).
        other => {
            return Err(OpPlanError::Plan(format!(
                "Invalid plan: registered op \"{other}\" has no normalizer — registry/normalizer \
                 mismatch"
            )));
        }
    })
}
