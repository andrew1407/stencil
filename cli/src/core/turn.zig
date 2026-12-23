//! The image-turn half of the core bridge (core/geometry/turnGeometry.hpp): a turn crosses the ABI
//! as {degrees, dx, dy}; shown = R(degrees)·(source − c) + c + (dx, dy), degrees clockwise on screen.
//! core.zig re-exports it as `core.turn`; the row-banded pixel turn is media/imageRows.zig's.
const std = @import("std");
const c = @import("cApi.zig");

pub const Turn = struct {
    degrees: f64 = 0,
    dx: f64 = 0,
    dy: f64 = 0,

    fn arr(t: Turn) [3]f64 {
        return .{ t.degrees, t.dx, t.dy };
    }
    fn of(a: [3]f64) Turn {
        return .{ .degrees = a[0], .dx = a[1], .dy = a[2] };
    }
};

/// Core's identity bound (TURN_EPS): below it a field is none.
const eps = 1e-9;

pub fn isTurned(t: Turn) bool {
    return @abs(t.degrees) >= eps or @abs(t.dx) >= eps or @abs(t.dy) >= eps;
}

/// `t` followed by `by` degrees about the shown point (px, py) of a `w`×`h` picture.
pub fn about(t: Turn, by: f64, px: f64, py: f64, w: f64, h: f64) Turn {
    const in = t.arr();
    var out: [3]f64 = undefined;
    c.stencil_cli_turnAbout(&in, by, px, py, w, h, &out);
    return Turn.of(out);
}

/// The same turn after a quarter turn of the whole picture.
pub fn quarter(t: Turn, clockwise: bool) Turn {
    const in = t.arr();
    var out: [3]f64 = undefined;
    c.stencil_cli_turnQuarter(&in, @intFromBool(clockwise), &out);
    return Turn.of(out);
}

/// The same turn after `n` clockwise quarter turns (negative = counter-clockwise).
pub fn quarters(t: Turn, n: i32) Turn {
    var out = t;
    var q = @mod(n, 4);
    while (q > 0) : (q -= 1) out = quarter(out, true);
    return out;
}

/// The same turn after a left-right flip of the whole picture.
pub fn mirror(t: Turn) Turn {
    const in = t.arr();
    var out: [3]f64 = undefined;
    c.stencil_cli_turnMirror(&in, &out);
    return Turn.of(out);
}

/// One tilt edit over flat [x0,y0,…] points, turned in place with `t`: the angle stops where an
/// in-bounds point would leave `w`×`h`. Returns the degrees applied.
pub fn edit(pts: []f64, t: *Turn, by: f64, px: f64, py: f64, w: f64, h: f64) f64 {
    var io = t.arr();
    const applied = c.stencil_cli_turnEdit(pts.ptr, @intCast(pts.len / 2), &io, by, px, py, w, h);
    t.* = Turn.of(io);
    return applied;
}

/// One line's flat points turned alone about `at`, their bbox centre when null, stopped as `edit`
/// stops. Returns the degrees applied.
pub fn line(pts: []f64, by: f64, at: ?[2]f64, w: f64, h: f64) f64 {
    const pivot: [*c]const f64 = if (at) |*p| p else null;
    return c.stencil_cli_rotateLine(pts.ptr, @intCast(pts.len / 2), by, pivot, w, h);
}

/// The 0-based index of a directive's line `n` — 1 the first, -1 the last — or null past `count`.
pub fn lineIndex(n: i64, count: usize) ?usize {
    if (n == 0 or @abs(n) > count) return null;
    return if (n > 0) @intCast(n - 1) else count - @as(usize, @intCast(-n));
}

/// (x, y) turned by `degrees` clockwise about (px, py): the map `edit` applies to the lines.
pub fn rotatePoint(x: f64, y: f64, degrees: f64, px: f64, py: f64) [2]f64 {
    const a = degrees * std.math.pi / 180.0;
    const vx = x - px;
    const vy = y - py;
    return .{ vx * @cos(a) - vy * @sin(a) + px, vx * @sin(a) + vy * @cos(a) + py };
}

const testing = std.testing;

test "about, quarter, mirror and edit cross the ABI as the corpus's first cases say" {
    const t = about(.{}, -90, 0, 0, 100, 80);
    try testing.expectApproxEqAbs(@as(f64, -90), t.degrees, 1e-9);
    try testing.expectApproxEqAbs(@as(f64, -10), t.dx, 1e-9);
    try testing.expectApproxEqAbs(@as(f64, -90), t.dy, 1e-9);
    const q = quarter(.{ .degrees = 12, .dx = 3, .dy = -4 }, true);
    try testing.expectEqual(Turn{ .degrees = 12, .dx = 4, .dy = 3 }, q);
    try testing.expectEqual(Turn{ .degrees = 12, .dx = 3, .dy = -4 }, quarters(q, -1));
    try testing.expectEqual(Turn{ .degrees = -12, .dx = -3, .dy = -4 }, mirror(.{ .degrees = 12, .dx = 3, .dy = -4 }));
    var pts = [_]f64{ 50, 40, 90, 40 };
    var e = Turn{};
    const applied = edit(&pts, &e, 45, 50, 40, 100, 60);
    try testing.expectApproxEqAbs(@as(f64, 30.00000165398615), applied, 1e-6);
    const r = rotatePoint(90, 40, applied, 50, 40);
    try testing.expectApproxEqAbs(pts[2], r[0], 1e-6);
    try testing.expectApproxEqAbs(pts[3], r[1], 1e-6);
    try testing.expect(isTurned(e) and !isTurned(.{}));
}

test "a line turns about its own centre or a pivot; its number counts from either end" {
    var pts = [_]f64{ 10, 10, 30, 10 };
    try testing.expectEqual(@as(f64, 90), line(&pts, 90, null, 100, 80));
    try testing.expectApproxEqAbs(@as(f64, 20), pts[0], 1e-9);
    try testing.expectApproxEqAbs(@as(f64, 0), pts[1], 1e-9);
    try testing.expectEqual(@as(f64, -90), line(&pts, -90, .{ 20, 0 }, 100, 80));
    try testing.expectApproxEqAbs(@as(f64, 40), pts[2], 1e-9);
    try testing.expectEqual(@as(?usize, 0), lineIndex(1, 3));
    try testing.expectEqual(@as(?usize, 2), lineIndex(-1, 3));
    try testing.expectEqual(@as(?usize, 0), lineIndex(-3, 3));
    for ([_]i64{ 0, 4, -4 }) |n| try testing.expectEqual(@as(?usize, null), lineIndex(n, 3));
}
