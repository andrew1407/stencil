//! Drift guard: src/core/pageFit.zig holds constants.json PAGE_FIT's mode and anchor names as Zig
//! tables (core matches them by these spellings). Fails on any name, order or default the two disagree on.
const std = @import("std");
const pageFit = @import("../../src/core/pageFit.zig");
const testing = std.testing;

const asset = @embedFile("constants.json");

fn expectKeys(obj: std.json.ObjectMap, want: []const [:0]const u8) !void {
    try testing.expectEqual(want.len, obj.count());
    for (obj.keys(), want) |k, w| try testing.expectEqualStrings(w, k);
}

test "the PAGE_FIT modes, anchors and defaults are the table's, in its order" {
    const a = testing.allocator;
    const parsed = try std.json.parseFromSlice(std.json.Value, a, asset, .{});
    defer parsed.deinit();
    const table = parsed.value.object.get("PAGE_FIT").?.object;
    try expectKeys(table.get("modes").?.object, &pageFit.fits);
    try expectKeys(table.get("anchors").?.object, &pageFit.anchors);
    try testing.expectEqualStrings(table.get("default").?.string, pageFit.default_fit);
    try testing.expectEqualStrings(table.get("defaultAnchor").?.string, pageFit.default_anchor);
}
