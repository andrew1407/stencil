//! The one-shot orientation edits in pipeline order — crop, flip, quarter turns, then the tilt —
//! each recorded as a frame step, so a `--layout-frame source` layout re-maps through them. The
//! tilt stops where a source-frame line point would leave the picture; a `current` layout never blocks it.
const std = @import("std");
const core = @import("../core.zig");
const image = @import("../media/image.zig");
const layout_mod = @import("../media/layout.zig");
const args = @import("../args.zig");
const steps_mod = @import("steps.zig");

const FrameStep = layout_mod.FrameStep;

/// The most steps `orient` and `tiltStep` record: crop, mirror, rotate, turn.
pub const max_steps = 4;

/// Crop, flip and rotate `img` as the flags ask; returns how many steps it wrote into `out`.
pub fn orient(gpa: std.mem.Allocator, img: *image.Rgba8, opts: args.Options, out: *[max_steps]FrameStep) !usize {
    var n: usize = 0;
    if (opts.crop) |spec| {
        const rect = steps_mod.resolveCropSpec(img.width, img.height, spec, opts.landscape) orelse return error.BadCrop;
        try steps_mod.cropInPlace(gpa, img, rect);
        out[n] = .{ .crop = .{ .x = @floatFromInt(rect.x), .y = @floatFromInt(rect.y) } };
        n += 1;
    }
    if (opts.flip) {
        out[n] = .{ .mirror = .{ .w = @floatFromInt(img.width) } };
        n += 1;
        try steps_mod.applyMirror(gpa, img);
    }
    if (@mod(opts.rotate, 4) != 0) {
        // The PRE-rotate (post-crop) dims the point mapping turns within.
        out[n] = .{ .rotate = .{ .quarters = opts.rotate, .w = @floatFromInt(img.width), .h = @floatFromInt(img.height) } };
        n += 1;
        try steps_mod.applyRotateBy(gpa, img, opts.rotate);
    }
    return n;
}

/// `--tilt-at` in the picture's pixels: under `--layout-frame source` it is a source point, mapped
/// through the steps so far as the layout's are (llm-contract §1), unclamped.
pub fn pivotIn(opts: args.Options, prior: []const FrameStep) ?[2]f64 {
    const at = opts.tilt_at orelse return null;
    if (opts.layout_frame != .source) return at;
    const m = layout_mod.mapPoint(prior, .{ .x = at[0], .y = at[1] });
    return .{ m.x, m.y };
}

/// Tilt `img` by `degrees` about `at` (its centre when null). `source_lines` are the layout's
/// lines still in the source frame, mapped through `prior` and clamped into the picture, as the editors
/// hold them, to stop the angle; null = no stop.
pub fn tiltStep(
    gpa: std.mem.Allocator,
    img: *image.Rgba8,
    degrees: f64,
    at: ?[2]f64,
    source_lines: ?[]const core.LineDraw,
    prior: []const FrameStep,
) !FrameStep {
    const w: f64 = @floatFromInt(img.width);
    const h: f64 = @floatFromInt(img.height);
    const p = at orelse [2]f64{ w / 2, h / 2 };
    var t = core.turn.Turn{};
    var applied = degrees;
    if (source_lines) |lines| {
        var pts: std.ArrayList(f64) = .empty;
        defer pts.deinit(gpa);
        for (lines) |line| {
            var i: usize = 0;
            while (i + 1 < line.points.len) : (i += 2) {
                const m = layout_mod.clampPoint(layout_mod.mapPoint(prior, .{ .x = line.points[i], .y = line.points[i + 1] }), img.width, img.height);
                try pts.appendSlice(gpa, &.{ m.x, m.y });
            }
        }
        applied = core.turn.edit(pts.items, &t, degrees, p[0], p[1], w, h);
    } else t = core.turn.about(t, degrees, p[0], p[1], w, h);
    try steps_mod.applyTurn(gpa, img, t);
    return .{ .turn = .{ .degrees = applied, .px = p[0], .py = p[1] } };
}

const testing = std.testing;

test "tiltStep: the picture keeps its size; a source line near the edge stops the angle" {
    const a = testing.allocator;
    var img = image.Rgba8{ .width = 100, .height = 60, .pixels = try a.alloc(u8, 100 * 60 * 4) };
    defer img.deinit(a);
    @memset(img.pixels, 255);
    const free = try tiltStep(a, &img, 45, null, null, &.{});
    try testing.expectEqual(@as(f64, 45), free.turn.degrees);
    try testing.expectEqual(@as(usize, 100), img.width);
    try testing.expectEqual(@as(u8, 0), img.pixels[3]); // a corner the turn uncovered
    const pts = [_]f64{ 50, 40, 90, 40 };
    const lines = [_]core.LineDraw{.{ .points = &pts, .color = "red", .thickness = 1, .point_size = 1, .style = "solid", .locked = false, .fill_color = "" }};
    const stopped = try tiltStep(a, &img, 45, .{ 50, 40 }, &lines, &.{});
    try testing.expectApproxEqAbs(@as(f64, 30), stopped.turn.degrees, 1e-5);
    try testing.expectEqual(@as(f64, 50), stopped.turn.px);
}
