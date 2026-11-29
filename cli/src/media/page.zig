//! Page-format policy: the A4 fallback, a blank's default pixel size, and the "<name>
//! <w>×<h>cm" label. Split out of pipeline.zig, which only ever hosted them — the
//! console (session header, /blank, /format) and the LLM plan executor are the other
//! callers. Pure: no image, no io.
const std = @import("std");
const core = @import("../core.zig");

const BLANK_DPI = 96.0; // the screen DPI every blank is rasterized at (mirrors the browser)

/// A named page format's cm size, falling back to A4 — the one place that fallback lives.
pub fn pageSizeOrA4(name: []const u8) core.Page {
    const z = core.zstr(name) orelse "";
    return core.namedPageSize(z) orelse core.namedPageSize("A4") orelse .{ .w = 21.0, .h = 29.7 };
}

/// A blank's default pixel size: explicit cm dims win, else the named page's (A4 when unnamed), always
/// at BLANK_DPI. The ONE blank-sizing derivation — --blank, /blank and the LLM blank op share it.
pub fn blankSizeFor(page: ?[]const u8, cm_w: f64, cm_h: f64) core.Size {
    const p = if (cm_w > 0 and cm_h > 0) core.Page{ .w = cm_w, .h = cm_h } else pageSizeOrA4(page orelse "A4");
    return core.defaultBlankSizePx(p.w, p.h, BLANK_DPI);
}

pub fn pageForImage(w: usize, h: usize) core.Page {
    return pageCmFor("", 0, 0, w, h, core.pageFit.default_fit);
}

/// The page name the one-shot `wrote` line reports against: an applied layout's pageSize
/// wins, then --blank's picked format, else "" (→ the A4 default). Pure; unit-tested.
pub fn effectivePageName(layout_page: ?[]const u8, blank_page: ?[]const u8) []const u8 {
    return layout_page orelse (blank_page orelse "");
}

/// The fit a one-shot run's page label reads: --page-fit wins over the layout's pageFit, else crop.
pub fn effectiveFit(flag: ?[:0]const u8, layout_fit: ?[:0]const u8) [:0]const u8 {
    return flag orelse (layout_fit orelse core.pageFit.default_fit);
}

/// A session's page in cm under `fit` (core pageFitDimensions): custom dims as picked, a named
/// format, else the A4 default — an unknown name and a dimless custom fall back to A4. The ONE
/// derivation the `wrote` label and the formula context share; a crop never reads the fit.
pub fn pageCmFor(page_size: []const u8, custom_w: f64, custom_h: f64, w: usize, h: usize, fit: [:0]const u8) core.Page {
    const custom = std.ascii.eqlIgnoreCase(page_size, "custom") and custom_w > 0 and custom_h > 0;
    const named = core.zstr(page_size) orelse "";
    const name: [:0]const u8 = if (custom) "custom" else if (core.namedPageSize(named) != null) named else "A4";
    return core.pageFit.dimensions(name, w, h, custom_w, custom_h, fit);
}

/// The pixel -> page map of a `w`×`h` image under the session's page pick (page = o + s·px, cm).
pub fn pageMapFor(page_size: []const u8, custom_w: f64, custom_h: f64, w: usize, h: usize, fit: [:0]const u8, anchor: [:0]const u8) core.PageMap {
    return core.pageFit.mapping(pageCmFor(page_size, custom_w, custom_h, w, h, fit), w, h, fit, anchor);
}

/// The page label beside the px size ("<name> <w>×<h>cm", "custom <w>×<h>cm", or the A4 default),
/// a non-crop fit named after it. The ONE derivation shared by the one-shot wrote line and
/// Session.pageFormatLabel; caller owns it.
pub fn pageLabelAlloc(gpa: std.mem.Allocator, page_size: []const u8, custom_w: f64, custom_h: f64, w: usize, h: usize, fit: [:0]const u8) ![]u8 {
    const name: []const u8 = if (page_size.len != 0) page_size else "A4";
    const dims = pageCmFor(page_size, custom_w, custom_h, w, h, fit);
    if (std.mem.eql(u8, fit, core.pageFit.default_fit)) return gpa.print("{s} {d}×{d}cm", .{ name, dims.w, dims.h });
    return gpa.print("{s} {d}×{d}cm {s}", .{ name, dims.w, dims.h, fit });
}
