//! The canonical page-format and colour-name tables, and the validators that consult
//! them. Both are embedded from `common/config/` — the same assets the other surfaces
//! read — because the CLI silently SKIPS a token it cannot parse.

use std::collections::HashSet;
use std::sync::LazyLock;

use super::errors::EditError;

/// The ISO page-format names the CLI's core recognizes (`A0`–`C10`), matched
/// case-insensitively — the canonical `PAGE_SIZES` table, embedded at compile time.
static PAGE_FORMATS: LazyLock<Vec<String>> = LazyLock::new(|| {
    let constants: serde_json::Value =
        serde_json::from_str(include_str!("../../../common/config/constants.json"))
            .expect("canonical common/config/constants.json is not valid JSON");
    constants["PAGE_SIZES"]
        .as_object()
        .expect("common/config/constants.json: PAGE_SIZES must be an object")
        .keys()
        .cloned()
        .collect()
});

/// Whether `name` is a known page-format token (case-insensitive). The CLI's `--blank`
/// parser silently SKIPS an unrecognized token, so reject one before it reaches argv.
pub(super) fn is_page_format(name: &str) -> bool {
    PAGE_FORMATS.iter().any(|f| f.eq_ignore_ascii_case(name))
}

/// The `PAGE_FIT` mode and anchor names the CLI's `--page-fit` / `--page-anchor` take.
static PAGE_FIT: LazyLock<(Vec<String>, Vec<String>)> = LazyLock::new(|| {
    let constants: serde_json::Value =
        serde_json::from_str(include_str!("../../../common/config/constants.json"))
            .expect("canonical common/config/constants.json is not valid JSON");
    let keys = |k: &str| -> Vec<String> {
        constants["PAGE_FIT"][k]
            .as_object()
            .unwrap_or_else(|| panic!("common/config/constants.json: PAGE_FIT.{k} must be an object"))
            .keys()
            .cloned()
            .collect()
    };
    (keys("modes"), keys("anchors"))
});

/// Whether `name` is a `PAGE_FIT` mode (case-insensitive, as the CLI reads it).
pub(super) fn is_page_fit(name: &str) -> bool {
    PAGE_FIT.0.iter().any(|f| f.eq_ignore_ascii_case(name))
}

/// Whether `name` is a `PAGE_FIT` anchor (case-insensitive, as the CLI reads it).
pub(super) fn is_page_anchor(name: &str) -> bool {
    PAGE_FIT.1.iter().any(|f| f.eq_ignore_ascii_case(name))
}

/// Refuse a `page_fit` / `page_anchor` the CLI's `--page-fit` / `--page-anchor` would refuse.
pub(super) fn check_page_fit(fit: Option<&str>, anchor: Option<&str>) -> Result<(), EditError> {
    if let Some(fit) = fit.filter(|f| !is_page_fit(f)) {
        return Err(EditError::Refused(format!(
            "`page_fit` \"{fit}\" is not a page fit — use crop, fitPortrait, fitLandscape, \
             placePortrait or placeLandscape"
        )));
    }
    if let Some(anchor) = anchor.filter(|a| !is_page_anchor(a)) {
        return Err(EditError::Refused(format!(
            "`page_anchor` \"{anchor}\" is not an anchor — use center, topLeft, topCenter, \
             topRight, leftCenter, rightCenter, bottomLeft, bottomCenter or bottomRight"
        )));
    }
    Ok(())
}

/// The CSS Color Level 4 keywords the core's `parseColor` recognizes, loaded from the
/// canonical `common/config/colorNames.json` at compile time.
static COLOR_NAMES: LazyLock<HashSet<String>> = LazyLock::new(|| {
    let table: std::collections::HashMap<String, String> =
        serde_json::from_str(include_str!("../../../common/config/colorNames.json"))
            .expect("canonical common/config/colorNames.json is not a valid name->hex object");
    table.into_keys().collect()
});

/// Whether `spec` is a colour `parseColor` accepts (`core/color/colorNames.cpp`):
/// `transparent`, `#` + 3/4/6/8 hex digits, or a CSS named colour.
pub(super) fn is_color(spec: &str) -> bool {
    let s = spec.trim().to_ascii_lowercase();
    if s.is_empty() {
        return false;
    }
    if s == "transparent" {
        return true;
    }
    if let Some(hex) = s.strip_prefix('#') {
        return matches!(hex.len(), 3 | 4 | 6 | 8) && hex.bytes().all(|b| b.is_ascii_hexdigit());
    }
    COLOR_NAMES.contains(s.as_str())
}

#[cfg(test)]
mod canonical_tables_tests {
    use super::*;

    #[test]
    fn color_table_has_148_names_and_validates() {
        assert_eq!(COLOR_NAMES.len(), 148);
        assert!(is_color("rebeccapurple"));
        assert!(is_color(" RebeccaPurple "));
        assert!(!is_color("notacolour"));
    }

    #[test]
    fn page_fit_tables_have_5_modes_and_9_anchors() {
        assert_eq!((PAGE_FIT.0.len(), PAGE_FIT.1.len()), (5, 9));
        assert!(is_page_fit("placePortrait") && is_page_fit("CROP"));
        assert!(!is_page_fit("stretch") && !is_page_fit(""));
        assert!(is_page_anchor("bottomRight") && !is_page_anchor("middle"));
    }

    #[test]
    fn page_format_table_has_33_names_and_validates() {
        assert_eq!(PAGE_FORMATS.len(), 33);
        assert!(is_page_format("a10"));
        assert!(is_page_format("C7"));
        assert!(!is_page_format("A11"));
        assert!(!is_page_format("Letter"));
    }
}

