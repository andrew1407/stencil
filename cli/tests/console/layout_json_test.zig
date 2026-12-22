//! The session's lines/layout JSON round trip (src/console/session/layoutJson.zig): combining,
//! quarter turns, tilts, re-crops, the lines pulled out of a document and a layout read back.
const std = @import("std");
const core = @import("../../src/core.zig");
const layoutJson = @import("../../src/console/session/layoutJson.zig");
const EditState = @import("../../src/console/session.zig").EditState;
const combineLinesJson = layoutJson.combineLinesJson;
const turnLinesJson = layoutJson.turnLinesJson;
const recropLinesJson = layoutJson.recropLinesJson;
const extractLinesJson = layoutJson.extractLinesJson;
const parseLayoutInto = layoutJson.parseLayoutInto;

const testing = std.testing;

test "combineLinesJson concatenates arrays, keeps duplicates, handles empties" {
    const a = testing.allocator;
    const m1 = try combineLinesJson(a, "[{\"a\":1}]", "[{\"b\":2}]");
    defer a.free(m1);
    try testing.expectEqualStrings("[{\"a\":1},{\"b\":2}]", m1);
    const m2 = try combineLinesJson(a, "[]", "[{\"b\":2}]");
    defer a.free(m2);
    try testing.expectEqualStrings("[{\"b\":2}]", m2);
    const m3 = try combineLinesJson(a, "[{\"a\":1}]", "[]");
    defer a.free(m3);
    try testing.expectEqualStrings("[{\"a\":1}]", m3);
    const m4 = try combineLinesJson(a, "[{\"a\":1}]", "[{\"a\":1}]");
    defer a.free(m4);
    try testing.expectEqualStrings("[{\"a\":1},{\"a\":1}]", m4);
}

test "turnLinesJson turns points as core::rotateLinePointsQuarter does, without clamping" {
    const a = testing.allocator;
    const src = "[{\"points\":[{\"x\":1,\"y\":2},{\"x\":20,\"y\":-1.5}],\"color\":\"#0f0\"}]";
    // Right in 16x12: (x, y) → (H − y, x); left: (x, y) → (y, W − x).
    const right = try turnLinesJson(a, src, 1, 16, 12);
    defer a.free(right);
    try testing.expectEqualStrings("[{\"points\":[{\"x\":10,\"y\":1},{\"x\":13.5,\"y\":20}],\"color\":\"#0f0\"}]", right);
    const left = try turnLinesJson(a, src, -1, 16, 12);
    defer a.free(left);
    try testing.expectEqualStrings("[{\"points\":[{\"x\":2,\"y\":15},{\"x\":-1.5,\"y\":-4}],\"color\":\"#0f0\"}]", left);
    const bad = try turnLinesJson(a, "not json", 1, 16, 12);
    defer a.free(bad);
    try testing.expectEqualStrings("not json", bad);
    const tenth = try turnLinesJson(a, "[{\"points\":[{\"x\":2,\"y\":0.1}]}]", -1, 16, 12);
    defer a.free(tenth);
    try testing.expectEqualStrings("[{\"points\":[{\"x\":0.1,\"y\":14}]}]", tenth); // one press, no drift
}

test "recropLinesJson scales the lines on a resize and clears them on a landscape/portrait flip" {
    const a = testing.allocator;
    const src = "[{\"points\":[{\"x\":4,\"y\":5},{\"x\":3,\"y\":2}],\"thickness\":2}]";
    const landscape = core.Rect{ .x = 0, .y = 0, .w = 16, .h = 12 };
    const half = try recropLinesJson(a, src, landscape, .{ .x = 4, .y = 3, .w = 8, .h = 6 });
    defer a.free(half);
    try testing.expectEqualStrings("[{\"points\":[{\"x\":2,\"y\":2.5},{\"x\":1.5,\"y\":1}],\"thickness\":2}]", half);
    const moved = try recropLinesJson(a, src, .{ .x = 0, .y = 0, .w = 8, .h = 6 }, .{ .x = 3, .y = 2, .w = 8, .h = 6 });
    defer a.free(moved);
    try testing.expectEqualStrings(src, moved);
    const flipped = try recropLinesJson(a, src, landscape, .{ .x = 0, .y = 0, .w = 8, .h = 12 });
    defer a.free(flipped);
    try testing.expectEqualStrings("[]", flipped);
}

test "extractLinesJson pulls the lines array, defaults to []" {
    const a = testing.allocator;
    const l = try extractLinesJson(a, "{\"lines\":[{\"color\":\"#f00\"}],\"imageFilter\":\"bw\"}");
    defer a.free(l);
    try testing.expectEqualStrings("[{\"color\":\"#f00\"}]", l);
    const none = try extractLinesJson(a, "{\"imageFilter\":\"bw\"}");
    defer a.free(none);
    try testing.expectEqualStrings("[]", none);
}

test "a layout's out-of-range numbers clamp instead of trapping" {
    const a = testing.allocator;
    var st: EditState = .{};
    defer st.deinit(a);
    try parseLayoutInto(a, "{\"rotationQuarters\":1e12,\"cropRect\":{\"x\":1e40,\"y\":-1e40,\"w\":12.7,\"h\":-0.5}}", &st);
    try testing.expectEqual(std.math.maxInt(i32), st.crop.?.x);
    try testing.expectEqual(std.math.minInt(i32), st.crop.?.y);
    try testing.expectEqual(@as(i32, 12), st.crop.?.w);
    try testing.expectEqual(@as(i32, 0), st.crop.?.h);
    try testing.expectEqual(core.normalizeQuarters(std.math.maxInt(i32)), st.rotation);
}

test "spinLinesJson and linePointsAlloc: a tilt turns every point about the pivot" {
    const a = std.testing.allocator;
    const src = "[{\"points\":[{\"x\":10,\"y\":5},{\"x\":5,\"y\":5}]}]";
    const spun = try layoutJson.spinLinesJson(a, src, 90, 5, 5);
    defer a.free(spun);
    const pts = try layoutJson.linePointsAlloc(a, spun);
    defer a.free(pts);
    try std.testing.expectEqual(@as(usize, 4), pts.len);
    try std.testing.expectApproxEqAbs(@as(f64, 5), pts[0], 1e-9);
    try std.testing.expectApproxEqAbs(@as(f64, 10), pts[1], 1e-9);
    const none = try layoutJson.linePointsAlloc(a, "not json");
    defer a.free(none);
    try std.testing.expectEqual(@as(usize, 0), none.len);
}

test "imageTurn reads as three finite numbers, degrees normalized; anything else is no tilt" {
    const a = std.testing.allocator;
    var st: EditState = .{};
    defer st.deinit(a);
    try parseLayoutInto(a, "{\"imageTurn\":{\"degrees\":190,\"dx\":1.5,\"dy\":-2}}", &st);
    try std.testing.expectEqual(core.turn.Turn{ .degrees = -170, .dx = 1.5, .dy = -2 }, st.turn);
    for ([_][]const u8{ "{\"imageTurn\":{\"degrees\":5,\"dx\":1}}", "{\"imageTurn\":7}", "{\"imageTurn\":{\"degrees\":\"5\",\"dx\":0,\"dy\":0}}" }) |bad| {
        var other: EditState = .{};
        defer other.deinit(a);
        try parseLayoutInto(a, bad, &other);
        try std.testing.expect(!core.turn.isTurned(other.turn));
    }
}
