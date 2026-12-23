//! Walks common/fixtures/geometry/turn.json through the core's turn ABI (src/core/turn.zig):
//! normalize (as a turn about the centre of an untilted picture), about, quarter, mirror, line and edit.
//! `source` has no ABI export the cli needs, so it is core's and the browser's to walk.
const std = @import("std");
const testing = std.testing;
const turn = @import("../src/core/turn.zig");
const corpus = @import("fixture_corpus.zig");

fn f(v: std.json.Value) f64 {
    return switch (v) {
        .integer => |i| @floatFromInt(i),
        .float => |x| x,
        else => std.math.nan(f64),
    };
}

fn turnOf(v: std.json.Value) turn.Turn {
    const o = v.object;
    return .{ .degrees = f(o.get("degrees").?), .dx = f(o.get("dx").?), .dy = f(o.get("dy").?) };
}

fn expectTurn(want: std.json.Value, got: turn.Turn) !void {
    const w = turnOf(want);
    try testing.expectApproxEqAbs(w.degrees, got.degrees, 1e-6);
    try testing.expectApproxEqAbs(w.dx, got.dx, 1e-6);
    try testing.expectApproxEqAbs(w.dy, got.dy, 1e-6);
}

test "turn corpus: every normalize, about, quarter, mirror and edit case matches" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const bytes = try std.Io.Dir.cwd().readFileAlloc(threaded.io(), corpus.corpus_root ++ "geometry/turn.json", a, .limited(1 << 20));
    const root = (try std.json.parseFromSliceLeaky(std.json.Value, a, bytes, .{})).object;
    var walked: usize = 0;
    for (root.get("normalize").?.array.items) |c| {
        const pair = c.array.items;
        try testing.expectApproxEqAbs(f(pair[1]), turn.about(.{}, f(pair[0]), 50, 40, 100, 80).degrees, 1e-6);
        walked += 1;
    }
    for (root.get("about").?.array.items) |c| {
        const o = c.object;
        const p = o.get("pivot").?.object;
        try expectTurn(o.get("expect").?, turn.about(turnOf(o.get("turn").?), f(o.get("degrees").?), f(p.get("x").?), f(p.get("y").?), f(o.get("w").?), f(o.get("h").?)));
        walked += 1;
    }
    for (root.get("quarter").?.array.items) |c| {
        const o = c.object;
        try expectTurn(o.get("expect").?, turn.quarter(turnOf(o.get("turn").?), o.get("clockwise").?.bool));
        walked += 1;
    }
    for (root.get("mirror").?.array.items) |c| {
        try expectTurn(c.object.get("expect").?, turn.mirror(turnOf(c.object.get("turn").?)));
        walked += 1;
    }
    for (root.get("line").?.array.items) |c| {
        const o = c.object;
        var pts: std.ArrayList(f64) = .empty;
        for (o.get("points").?.array.items) |pt| try pts.appendSlice(a, &.{ f(pt.object.get("x").?), f(pt.object.get("y").?) });
        const p = o.get("pivot").?;
        const at: ?[2]f64 = if (p == .object) .{ f(p.object.get("x").?), f(p.object.get("y").?) } else null;
        try testing.expectApproxEqAbs(f(o.get("expectDegrees").?), turn.line(pts.items, f(o.get("degrees").?), at, f(o.get("w").?), f(o.get("h").?)), 1e-6);
        for (o.get("expectPoints").?.array.items, 0..) |pt, k| {
            try testing.expectApproxEqAbs(f(pt.object.get("x").?), pts.items[2 * k], 1e-6);
            try testing.expectApproxEqAbs(f(pt.object.get("y").?), pts.items[2 * k + 1], 1e-6);
        }
        walked += 1;
    }
    for (root.get("edit").?.array.items) |c| {
        const o = c.object;
        var pts: std.ArrayList(f64) = .empty;
        for (o.get("points").?.array.items) |pt| try pts.appendSlice(a, &.{ f(pt.object.get("x").?), f(pt.object.get("y").?) });
        var t = turnOf(o.get("turn").?);
        const p = o.get("pivot").?.object;
        const applied = turn.edit(pts.items, &t, f(o.get("degrees").?), f(p.get("x").?), f(p.get("y").?), f(o.get("w").?), f(o.get("h").?));
        try testing.expectApproxEqAbs(f(o.get("expectDegrees").?), applied, 1e-6);
        try expectTurn(o.get("expectTurn").?, t);
        for (o.get("expectPoints").?.array.items, 0..) |pt, k| {
            try testing.expectApproxEqAbs(f(pt.object.get("x").?), pts.items[2 * k], 1e-6);
            try testing.expectApproxEqAbs(f(pt.object.get("y").?), pts.items[2 * k + 1], 1e-6);
        }
        walked += 1;
    }
    try testing.expect(walked >= 10);
}
