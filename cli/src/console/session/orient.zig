//! The turns — a quarter turn, a left-right flip and a tilt of the shown view, and one line's own. Each pushes
//! one snapshot; the crop, the tilt and the lines ride along as the browser's rotate and flip carry them.
const std = @import("std");
const Session = @import("../session.zig").Session;
const core = @import("../../core.zig");
const rotateCropQuarters = @import("../session.zig").rotateCropQuarters;
const layoutJson = @import("layoutJson.zig");

/// Rotate by `n` quarter-turns (clockwise). The crop and the lines ride along into the new space,
/// the lines turning inside the pre-turn view as the browser's rotate turns them.
pub fn applyRotate(self: *Session, n: i32) !void {
    const cur = self.state();
    var next = try cur.dupe(self.gpa);
    errdefer next.deinit(self.gpa);
    const orig = self.original.?;
    const view = if (cur.crop) |cr| core.Size{ .w = cr.w, .h = cr.h } else core.rotatedDims(@intCast(orig.width), @intCast(orig.height), cur.rotation);
    if (next.crop) |cr| next.crop = rotateCropQuarters(cr, cur.rotation, @intCast(orig.width), @intCast(orig.height), n).crop;
    if (next.lines_json.len != 0) {
        const turned = try layoutJson.turnLinesJson(self.gpa, next.lines_json, n, view.w, view.h);
        self.gpa.free(next.lines_json);
        next.lines_json = turned;
    }
    next.rotation = core.normalizeQuarters(cur.rotation + n);
    next.turn = core.turn.quarters(cur.turn, n);
    try self.pushState(next);
}

/// Mirror the shown view left-right: the crop reflects across the turned width, the turn negates and
/// the lines mirror inside the view, as the browser's flip does them.
pub fn applyFlip(self: *Session) !void {
    const cur = self.state();
    var next = try cur.dupe(self.gpa);
    errdefer next.deinit(self.gpa);
    const orig = self.original.?;
    const ow: i32 = @intCast(orig.width);
    const oh: i32 = @intCast(orig.height);
    const view_w = if (cur.crop) |cr| cr.w else core.rotatedDims(ow, oh, cur.rotation).w;
    if (cur.crop) |cr| next.crop = core.mirrorEdit(cr, cur.rotation, ow, oh).crop;
    if (next.lines_json.len != 0) {
        const flipped = try layoutJson.mirrorLinesJson(self.gpa, next.lines_json, view_w);
        self.gpa.free(next.lines_json);
        next.lines_json = flipped;
    }
    next.rotation = core.normalizeQuarters(-cur.rotation);
    next.mirrored = !cur.mirrored;
    next.turn = core.turn.mirror(cur.turn);
    try self.pushState(next);
}

/// Tilt the shown view by `degrees` clockwise about the view pixel `at` (its centre when null), the
/// lines along; the angle stops where an in-bounds point would leave the view. Returns the degrees
/// applied; nothing is pushed when that is none.
pub fn applyTilt(self: *Session, degrees: f64, at: ?[2]f64) !f64 {
    const cur = self.state();
    const view = self.current();
    const w: f64 = @floatFromInt(view.width);
    const h: f64 = @floatFromInt(view.height);
    const p = at orelse [2]f64{ w / 2, h / 2 };
    const pts = try layoutJson.linePointsAlloc(self.gpa, cur.lines());
    defer self.gpa.free(pts);
    var t = cur.turn;
    const applied = core.turn.edit(pts, &t, degrees, p[0], p[1], w, h);
    if (applied == 0) return 0;
    var next = try cur.dupe(self.gpa);
    errdefer next.deinit(self.gpa);
    next.turn = t;
    if (next.lines_json.len != 0) {
        const turned = try layoutJson.spinLinesJson(self.gpa, next.lines_json, applied, p[0], p[1]);
        self.gpa.free(next.lines_json);
        next.lines_json = turned;
    }
    try self.pushState(next);
    return applied;
}

/// Turn drawn line `n` alone (1 the first, -1 the last) by `degrees` clockwise about the view pixel `at`,
/// its own centre when null, stopped at the view's edge. Returns the degrees applied; nothing is
/// pushed when that is none. error.NoSuchLine when the picture has no line `n`.
pub fn applyRotateLine(self: *Session, n: i64, degrees: f64, at: ?[2]f64) !f64 {
    const cur = self.state();
    const view = self.current();
    var turned = try layoutJson.spinLineJson(self.gpa, cur.lines(), n, degrees, at, @floatFromInt(view.width), @floatFromInt(view.height));
    defer self.gpa.free(turned.lines);
    if (turned.applied == 0) return 0;
    var next = try cur.dupe(self.gpa);
    errdefer next.deinit(self.gpa);
    std.mem.swap([]u8, &next.lines_json, &turned.lines);
    try self.pushState(next);
    return turned.applied;
}
