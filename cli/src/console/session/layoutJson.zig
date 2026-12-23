//! The lines/layout JSON the session round-trips: pulling the lines array out of a layout
//! document, combining two, reading a layout back into an `EditState`, and the typed member
//! lookups those need.
const std = @import("std");
const image = @import("../../media/image.zig");
const core = @import("../../core.zig");
const layout_mod = @import("../../media/layout.zig");
const EditState = @import("../session.zig").EditState;
const json = @import("../../json/value.zig");

pub fn rasterizeLinesJson(gpa: std.mem.Allocator, img: *image.Rgba8, lines_json: []const u8) void {
    const wrapped = gpa.print("{{\"lines\":{s}}}", .{lines_json}) catch return;
    defer gpa.free(wrapped);
    var parsed = layout_mod.parse(gpa, wrapped) catch return;
    defer parsed.deinit();
    for (parsed.lines) |line| {
        core.rasterizeLine(img.pixels, @intCast(img.width), @intCast(img.height), line);
    }
}

/// Extract the `lines` array of a layout JSON document as an owned JSON array string ("[]" if
/// absent). Caller owns the result.
pub fn extractLinesJson(gpa: std.mem.Allocator, layout_bytes: []const u8) ![]u8 {
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, layout_bytes, .{}) catch return gpa.dupe(u8, "[]");
    defer parsed.deinit();
    if (parsed.value == .object) {
        if (parsed.value.object.get("lines")) |lv| {
            if (lv == .array) return std.json.Stringify.valueAlloc(gpa, lv, .{});
        }
    }
    return gpa.dupe(u8, "[]");
}

/// `/apply <src> combine`: two JSON array strings ("[...]") concatenated, duplicates kept, as the
/// browser's layoutInstall combine joins them, cut at the layout caps on every draw. Caller owns it.
pub fn combineLinesJson(gpa: std.mem.Allocator, a: []const u8, b: []const u8) ![]u8 {
    const ai = innerArray(a);
    const bi = innerArray(b);
    if (ai.len == 0) return gpa.dupe(u8, if (bi.len == 0) "[]" else b);
    if (bi.len == 0) return gpa.dupe(u8, a);
    return gpa.print("[{s},{s}]", .{ ai, bi });
}

/// The contents between the outermost `[` `]` of a JSON array string, trimmed (empty if none).
pub fn innerArray(s: []const u8) []const u8 {
    const t = std.mem.trim(u8, s, " \t\r\n");
    if (t.len < 2 or t[0] != '[' or t[t.len - 1] != ']') return "";
    return std.mem.trim(u8, t[1 .. t.len - 1], " \t\r\n");
}

/// `n` clockwise quarter-turns of every point in a JSON lines array inside the pre-turn `w`×`h` view,
/// unclamped: core::rotateLinePointsQuarter's map (layout.mapPoint). Caller owns the result.
pub fn turnLinesJson(gpa: std.mem.Allocator, lines_json: []const u8, n: i32, w: i32, h: i32) ![]u8 {
    return mapLinesJson(gpa, lines_json, .{ .turn = .{ .quarters = core.normalizeQuarters(n), .w = @floatFromInt(w), .h = @floatFromInt(h) } });
}
/// Every point mirrored left-right inside a `w`-wide view (core::mirrorLinePoints). Caller owns it.
pub fn mirrorLinesJson(gpa: std.mem.Allocator, lines_json: []const u8, w: i32) ![]u8 {
    return mapLinesJson(gpa, lines_json, .{ .mirror = @floatFromInt(w) });
}

/// Every point turned `degrees` clockwise about (px, py), unclamped: a tilt's line map. Caller owns it.
pub fn spinLinesJson(gpa: std.mem.Allocator, lines_json: []const u8, degrees: f64, px: f64, py: f64) ![]u8 {
    return mapLinesJson(gpa, lines_json, .{ .spin = .{ .degrees = degrees, .px = px, .py = py } });
}

/// Every line's points as flat [x0,y0,…], in order (none when it is no array). Caller owns it.
pub fn linePointsAlloc(gpa: std.mem.Allocator, lines_json: []const u8) ![]f64 {
    var out: std.ArrayList(f64) = .empty;
    errdefer out.deinit(gpa);
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, lines_json, .{}) catch return out.toOwnedSlice(gpa);
    defer parsed.deinit();
    if (parsed.value != .array) return out.toOwnedSlice(gpa);
    for (parsed.value.array.items) |line| try appendPoints(gpa, &out, line);
    return out.toOwnedSlice(gpa);
}

/// A layout line's point values, none when it carries no such array.
fn pointsOf(line: std.json.Value) []std.json.Value {
    if (line != .object) return &.{};
    const points = line.object.get("points") orelse return &.{};
    return if (points == .array) points.array.items else &.{};
}

fn appendPoints(gpa: std.mem.Allocator, out: *std.ArrayList(f64), line: std.json.Value) !void {
    for (pointsOf(line)) |pt| if (pt == .object) {
        try out.appendSlice(gpa, &.{ numOf(pt.object.get("x") orelse .null), numOf(pt.object.get("y") orelse .null) });
    };
}

/// The lines with line `n` alone turned about `at` (its own centre when null) inside a `w`×`h` view, and
/// the degrees the edge let through. The caller owns `lines`; error.NoSuchLine for a line not there.
pub fn spinLineJson(gpa: std.mem.Allocator, lines_json: []const u8, n: i64, degrees: f64, at: ?[2]f64, w: f64, h: f64) !struct { lines: []u8, applied: f64 } {
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, lines_json, .{}) catch return error.NoSuchLine;
    defer parsed.deinit();
    if (parsed.value != .array) return error.NoSuchLine;
    const all = parsed.value.array.items;
    const line = all[core.turn.lineIndex(n, all.len) orelse return error.NoSuchLine];
    var flat: std.ArrayList(f64) = .empty;
    defer flat.deinit(gpa);
    try appendPoints(gpa, &flat, line);
    const applied = core.turn.line(flat.items, degrees, at, w, h);
    var k: usize = 0;
    for (pointsOf(line)) |*pt| if (pt.* == .object) {
        try pt.object.put(parsed.arena.allocator(), "x", json.number(flat.items[k]));
        try pt.object.put(parsed.arena.allocator(), "y", json.number(flat.items[k + 1]));
        k += 2;
    };
    return .{ .lines = try std.json.Stringify.valueAlloc(gpa, parsed.value, .{}), .applied = applied };
}

/// The number of lines in a JSON lines array.
pub fn lineCount(gpa: std.mem.Allocator, lines_json: []const u8) usize {
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, lines_json, .{}) catch return 0;
    defer parsed.deinit();
    return if (parsed.value == .array) parsed.value.array.items.len else 0;
}

/// The lines as the browser's crop recalcs them when window `old` becomes `new`: a landscape/portrait
/// flip clears them, any other resize scales every point (browser scaleLinePoints). Caller owns it.
pub fn recropLinesJson(gpa: std.mem.Allocator, lines_json: []const u8, old: core.Rect, new: core.Rect) ![]u8 {
    const change = core.cropChange(old, new);
    if (change.orientation_changed) return gpa.dupe(u8, "[]");
    if (change.scale == 1) return gpa.dupe(u8, lines_json);
    return mapLinesJson(gpa, lines_json, .{ .scale = change.scale });
}

const PointMap = union(enum) {
    turn: struct { quarters: i32, w: f64, h: f64 },
    scale: f64,
    mirror: f64,
    spin: struct { degrees: f64, px: f64, py: f64 },

    // Three clockwise quarters are the browser's one left press: (x, y) → (y, W − x), exact.
    fn apply(self: PointMap, p: layout_mod.Point) layout_mod.Point {
        return switch (self) {
            .scale => |s| .{ .x = p.x * s, .y = p.y * s },
            .mirror => |w| .{ .x = w - p.x, .y = p.y },
            .spin => |s| blk: {
                const r = core.turn.rotatePoint(p.x, p.y, s.degrees, s.px, s.py);
                break :blk .{ .x = r[0], .y = r[1] };
            },
            .turn => |t| if (t.quarters == 3) .{ .x = p.y, .y = t.w - p.x } else layout_mod.mapPoint(&.{.{ .rotate = .{ .quarters = t.quarters, .w = t.w, .h = t.h } }}, p),
        };
    }
};

fn mapLinesJson(gpa: std.mem.Allocator, lines_json: []const u8, m: PointMap) ![]u8 {
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, lines_json, .{}) catch return gpa.dupe(u8, lines_json);
    defer parsed.deinit();
    if (parsed.value != .array) return gpa.dupe(u8, lines_json);
    for (parsed.value.array.items) |line_v| {
        if (line_v != .object) continue;
        const pv = line_v.object.get("points") orelse continue;
        if (pv != .array) continue;
        for (pv.array.items) |pt_v| {
            if (pt_v != .object) continue;
            const xp = pt_v.object.getPtr("x") orelse continue;
            const yp = pt_v.object.getPtr("y") orelse continue;
            const p = m.apply(.{ .x = numOf(xp.*), .y = numOf(yp.*) });
            xp.* = json.number(p.x);
            yp.* = json.number(p.y);
        }
    }
    return std.json.Stringify.valueAlloc(gpa, parsed.value, .{});
}

fn numOf(v: std.json.Value) f64 {
    return switch (v) {
        .integer => |i| @floatFromInt(i),
        .float => |f| f,
        else => 0,
    };
}

/// Read a server layout document into an EditState (mirror, rotation, crop, filter, lines).
pub fn parseLayoutInto(gpa: std.mem.Allocator, layout_bytes: []const u8, out: *EditState) !void {
    out.lines_json = try extractLinesJson(gpa, layout_bytes);
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, layout_bytes, .{}) catch return;
    defer parsed.deinit();
    if (parsed.value != .object) return;
    const obj = parsed.value.object;
    if (json.str(obj, "imageFilter")) |m| out.filter_mode = try gpa.dupe(u8, m);
    if (json.str(obj, "filterColor")) |c| out.filter_color = try gpa.dupe(u8, c);
    if (json.intAt(i32, obj, "rotationQuarters")) |r| out.rotation = core.normalizeQuarters(r);
    if (obj.get("mirrored")) |mv| out.mirrored = mv == .bool and mv.bool;
    if (obj.get("imageTurn")) |tv| out.turn = imageTurn(tv);
    if (obj.get("cropRect")) |cv| {
        if (cv == .object) {
            // {x,y,w,h}, or the legacy {x,y,width,height} older uploads carry (canonical keys winning), all four
            // numbers, as the browser's normalizeCropRect reads it (common/fixtures/layout/_schema.md): else no crop.
            const co = cv.object;
            const nan = std.math.nan(f64);
            const w_key: []const u8 = if (co.contains("w")) "w" else "width";
            const h_key: []const u8 = if (co.contains("h")) "h" else "height";
            const r = [4]f64{ json.num(co, "x", nan), json.num(co, "y", nan), json.num(co, w_key, nan), json.num(co, h_key, nan) };
            if (!std.math.isNan(r[0]) and !std.math.isNan(r[1]) and !std.math.isNan(r[2]) and !std.math.isNan(r[3])) {
                out.crop = .{ .x = json.clamped(i32, r[0]), .y = json.clamped(i32, r[1]), .w = json.clamped(i32, r[2]), .h = json.clamped(i32, r[3]) };
            }
        }
    }
}

/// `imageTurn` as an object of three finite numbers, degrees normalized; anything else is no tilt.
pub fn imageTurn(v: std.json.Value) core.turn.Turn {
    if (v != .object) return .{};
    var f: [3]f64 = undefined;
    inline for (.{ "degrees", "dx", "dy" }, 0..) |key, i| {
        const n = v.object.get(key) orelse return .{};
        if (n != .integer and n != .float) return .{};
        f[i] = numOf(n);
        if (!std.math.isFinite(f[i])) return .{};
    }
    return .{ .degrees = core.turn.about(.{}, f[0], 0, 0, 0, 0).degrees, .dx = f[1], .dy = f[2] };
}

pub const jsonStr = json.str;

pub fn jsonNum(obj: std.json.ObjectMap, key: []const u8) f64 {
    return json.num(obj, key, 0);
}
