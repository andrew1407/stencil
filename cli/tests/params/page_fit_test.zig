//! `--page-fit` / `--page-anchor`: the flags parse to the table's spelling and refuse anything
//! else, a layout's pageFit reads the same way, and the fit reaches the page label — never a cm crop.
const std = @import("std");
const testing = std.testing;
const args = @import("../../src/args.zig");
const pipeline = @import("../../src/pipeline.zig");
const page = @import("../../src/media/page.zig");
const layout = @import("../../src/media/layout.zig");

test "argv: --page-fit / --page-anchor take a table name in any case" {
    const argv = [_][:0]const u8{ "-i", "in.png", "--page-fit", "PlacePortrait", "--page-anchor", "topleft", "out.png" };
    const o = try args.parse(&argv);
    try testing.expectEqualStrings("placePortrait", o.page_fit.?);
    try testing.expectEqualStrings("topLeft", o.page_anchor.?);
    const none = [_][:0]const u8{ "-i", "in.png", "out.png" };
    const d = try args.parse(&none);
    try testing.expect(d.page_fit == null and d.page_anchor == null);
    // An anchor beside a non-place fit is accepted (and ignored by the mapping).
    const lone = [_][:0]const u8{ "-i", "in.png", "--page-anchor", "center", "out.png" };
    try testing.expectEqualStrings("center", (try args.parse(&lone)).page_anchor.?);
}

test "argv: an unknown fit or anchor, or a missing value, is refused" {
    const bad_fit = [_][:0]const u8{ "-i", "in.png", "--page-fit", "stretch", "out.png" };
    try testing.expectError(args.Error.BadValue, args.parse(&bad_fit));
    const bad_anchor = [_][:0]const u8{ "-i", "in.png", "--page-anchor", "middle", "out.png" };
    try testing.expectError(args.Error.BadValue, args.parse(&bad_anchor));
    const missing = [_][:0]const u8{ "-i", "in.png", "--page-fit" };
    try testing.expectError(args.Error.MissingValue, args.parse(&missing));
}

test "page label: crop is unchanged, another fit forces the orientation and is named" {
    const a = testing.allocator;
    const crop = try pipeline.pageLabelAlloc(a, "A3", 0, 0, 800, 600, "crop");
    defer a.free(crop);
    try testing.expectEqualStrings("A3 42×29.7cm", crop);
    const fit = try pipeline.pageLabelAlloc(a, "A3", 0, 0, 800, 600, "fitPortrait");
    defer a.free(fit);
    try testing.expectEqualStrings("A3 29.7×42cm fitPortrait", fit);
    const custom = try pipeline.pageLabelAlloc(a, "custom", 30, 10, 100, 800, "placePortrait");
    defer a.free(custom);
    try testing.expectEqualStrings("custom 10×30cm placePortrait", custom);
    // A dimless custom pick and an unknown name both measure against A4.
    const dimless = page.pageCmFor("custom", 0, 0, 800, 600, "crop");
    try testing.expect(dimless.w == 29.7 and dimless.h == 21);
    const unknown = page.pageCmFor("Letter", 0, 0, 600, 800, "fitLandscape");
    try testing.expect(unknown.w == 29.7 and unknown.h == 21);
}

test "precedence: --page-fit wins over the layout's pageFit, else crop" {
    try testing.expectEqualStrings("fitLandscape", page.effectiveFit("fitLandscape", "placePortrait"));
    try testing.expectEqualStrings("placePortrait", page.effectiveFit(null, "placePortrait"));
    try testing.expectEqualStrings("crop", page.effectiveFit(null, null));
}

test "page map: crop matches the old per-axis scale; place is uniform at its anchor" {
    const crop = page.pageMapFor("", 0, 0, 800, 600, "crop", "center");
    try testing.expectApproxEqAbs(29.7 / 800.0, crop.sx, 1e-15);
    try testing.expectApproxEqAbs(21.0 / 600.0, crop.sy, 1e-15);
    const placed = page.pageMapFor("", 0, 0, 800, 600, "placeLandscape", "bottomLeft");
    const s: f64 = @min(29.7 / 800.0, 21.0 / 600.0);
    try testing.expectApproxEqAbs(s, placed.sx, 1e-15);
    try testing.expectApproxEqAbs(0, placed.ox, 1e-12);
    try testing.expectApproxEqAbs(21.0 - 600 * s, placed.oy, 1e-12);
}

test "cm crop: the rect is the pre-fit one, while the page label follows the fit" {
    // 800x600 is A4 landscape: 29.7cm across, so 10cm = 800/29.7*10 px, whatever the fit.
    const crop = pipeline.resolveCropSpec(800, 600, "x2=10cm", false).?;
    try testing.expectEqual(@as(i32, @intFromFloat(@round(800.0 / 29.7 * 10))), crop.w);
    const a = testing.allocator;
    const plain = try page.pageLabelAlloc(a, "", 0, 0, 800, 600, "crop");
    defer a.free(plain);
    const fitted = try page.pageLabelAlloc(a, "", 0, 0, 800, 600, "fitPortrait");
    defer a.free(fitted);
    try testing.expect(!std.mem.eql(u8, plain, fitted));
}

test "layout: pageFit / pageAnchor read as the table spells them; junk is unset" {
    const a = testing.allocator;
    var doc = try layout.parse(a, "{\"pageSize\":\"A3\",\"pageFit\":\"placeLandscape\",\"pageAnchor\":\"topRight\",\"lines\":[]}");
    defer doc.deinit();
    try testing.expectEqualStrings("placeLandscape", doc.page_fit.?);
    try testing.expectEqualStrings("topRight", doc.page_anchor.?);
    var junk = try layout.parse(a, "{\"pageFit\":\"nope\",\"pageAnchor\":7}");
    defer junk.deinit();
    try testing.expect(junk.page_fit == null and junk.page_anchor == null);
}
