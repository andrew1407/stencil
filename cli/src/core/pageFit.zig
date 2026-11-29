//! Page fit: how image pixels map onto the page in cm (constants.json PAGE_FIT), over core's
//! pageFitDimensions / pageMapping. The image is never resampled, only the numbers change.
//! Twin of browser/js/core/parse/pageFit.js; tests/config/page_fit_drift_test.zig pins the names.
const std = @import("std");
const c = @import("cApi.zig");
const Page = @import("../core.zig").Page;

pub const fits = [_][:0]const u8{ "crop", "fitPortrait", "fitLandscape", "placePortrait", "placeLandscape" };
pub const anchors = [_][:0]const u8{ "center", "bottomLeft", "bottomRight", "topLeft", "topRight", "bottomCenter", "topCenter", "leftCenter", "rightCenter" };
pub const default_fit: [:0]const u8 = fits[0];
pub const default_anchor: [:0]const u8 = anchors[0];

/// page = (ox + sx·px, oy + sy·py) in cm, origin at the page's top-left.
pub const PageMap = struct { sx: f64 = 0, sy: f64 = 0, ox: f64 = 0, oy: f64 = 0 };

/// `name` in any case as the table spells it (core matches exactly); null when unknown.
pub fn fitName(name: []const u8) ?[:0]const u8 {
    return lookup(&fits, name);
}

pub fn anchorName(name: []const u8) ?[:0]const u8 {
    return lookup(&anchors, name);
}

fn lookup(table: []const [:0]const u8, name: []const u8) ?[:0]const u8 {
    for (table) |n| if (std.ascii.eqlIgnoreCase(n, name)) return n;
    return null;
}

/// Whether the fit keeps the aspect and reads an anchor.
pub fn isPlace(fit: []const u8) bool {
    return std.mem.eql(u8, fit, "placePortrait") or std.mem.eql(u8, fit, "placeLandscape");
}

fn side(px: usize) c_int {
    return @intCast(@min(px, std.math.maxInt(c_int)));
}

/// The page in cm for a known format name (or "custom" with its dims) under `fit`.
pub fn dimensions(name: [:0]const u8, w: usize, h: usize, custom_w: f64, custom_h: f64, fit: [:0]const u8) Page {
    var out_w: f64 = 0;
    var out_h: f64 = 0;
    c.stencil_cli_pageFitDimensions(name.ptr, side(w), side(h), custom_w, custom_h, fit.ptr, &out_w, &out_h);
    return .{ .w = out_w, .h = out_h };
}

/// The pixel -> page map of a `w`×`h` image on `dims`; all zero for an empty image.
pub fn mapping(dims: Page, w: usize, h: usize, fit: [:0]const u8, anchor: [:0]const u8) PageMap {
    var out: [4]f64 = .{ 0, 0, 0, 0 };
    c.stencil_cli_pageMapping(dims.w, dims.h, side(w), side(h), fit.ptr, anchor.ptr, &out);
    return .{ .sx = out[0], .sy = out[1], .ox = out[2], .oy = out[3] };
}

const testing = std.testing;

test "fitName / anchorName take any case and hand back the table's spelling" {
    try testing.expectEqualStrings("placePortrait", fitName("PLACEPORTRAIT").?);
    try testing.expectEqualStrings("bottomLeft", anchorName("bottomleft").?);
    try testing.expect(fitName("stretch") == null and fitName("") == null);
    try testing.expect(anchorName("middle") == null);
    try testing.expect(isPlace("placeLandscape") and !isPlace("fitLandscape") and !isPlace("crop"));
}

test "dimensions: crop orients to the image, fit/place force it, custom passes through crop" {
    const eqp = struct {
        fn f(want: Page, got: Page) !void {
            try testing.expectApproxEqAbs(want.w, got.w, 1e-12);
            try testing.expectApproxEqAbs(want.h, got.h, 1e-12);
        }
    }.f;
    try eqp(.{ .w = 29.7, .h = 21 }, dimensions("A4", 800, 600, 0, 0, "crop"));
    try eqp(.{ .w = 21, .h = 29.7 }, dimensions("A4", 600, 800, 0, 0, "crop"));
    try eqp(.{ .w = 30, .h = 10 }, dimensions("custom", 100, 800, 30, 10, "crop"));
    try eqp(.{ .w = 21, .h = 29.7 }, dimensions("A4", 800, 600, 0, 0, "fitPortrait"));
    try eqp(.{ .w = 42, .h = 29.7 }, dimensions("A3", 600, 800, 0, 0, "placeLandscape"));
    try eqp(.{ .w = 10, .h = 30 }, dimensions("custom", 800, 100, 30, 10, "fitPortrait"));
}

test "mapping: crop and fit stretch per axis; place is uniform and sits at its anchor" {
    const crop = mapping(.{ .w = 29.7, .h = 21 }, 800, 600, "crop", "center");
    try testing.expectApproxEqAbs(29.7 / 800.0, crop.sx, 1e-15);
    try testing.expectApproxEqAbs(21.0 / 600.0, crop.sy, 1e-15);
    try testing.expect(crop.ox == 0 and crop.oy == 0);
    const fit = mapping(.{ .w = 21, .h = 29.7 }, 800, 600, "fitPortrait", "topLeft");
    try testing.expectApproxEqAbs(21.0 / 800.0, fit.sx, 1e-15);
    try testing.expectApproxEqAbs(29.7 / 600.0, fit.sy, 1e-15);
    try testing.expect(fit.ox == 0 and fit.oy == 0);
    // 800x600 on portrait A4: s = 21/800, so the image is 15.75cm tall in a 29.7cm page.
    const s: f64 = 21.0 / 800.0;
    const centre = mapping(.{ .w = 21, .h = 29.7 }, 800, 600, "placePortrait", "center");
    try testing.expectApproxEqAbs(s, centre.sx, 1e-15);
    try testing.expectApproxEqAbs(s, centre.sy, 1e-15);
    try testing.expectApproxEqAbs(0, centre.ox, 1e-12);
    try testing.expectApproxEqAbs((29.7 - 600 * s) / 2, centre.oy, 1e-12);
    const low = mapping(.{ .w = 21, .h = 29.7 }, 800, 600, "placePortrait", "bottomRight");
    try testing.expectApproxEqAbs(29.7 - 600 * s, low.oy, 1e-12);
    const top = mapping(.{ .w = 21, .h = 29.7 }, 800, 600, "placePortrait", "topCenter");
    try testing.expectApproxEqAbs(0, top.oy, 1e-12);
    try testing.expect(mapping(.{ .w = 21, .h = 29.7 }, 0, 0, "placePortrait", "center").sx == 0);
}
