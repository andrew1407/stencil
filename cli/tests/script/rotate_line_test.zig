//! `@rotate-line` through the script modes: `--script` draws the one line turned, an `@undo` takes it
//! back and a missing line stops the run; `--script-plan` writes the shown lines again as one `layout`.
const std = @import("std");
const testing = std.testing;

const run = @import("../../src/script/run.zig");
const scriptCore = @import("../../src/script/core.zig");
const sequence = @import("../../src/script/plan/sequence.zig");
const pixelsOf = @import("pixels.zig").pixelsOf;

const source = "@source ../common/samples/sample.png:\n";

/// The pixels `body` saves, run on the sample.
fn pixels(io: std.Io, comptime name: []const u8, comptime body: []const u8) ![]u8 {
    const dir = std.Io.Dir.cwd();
    const stc = "stencil_rotate_line_" ++ name ++ ".stc";
    const png = "stencil_rotate_line_" ++ name ++ ".png";
    try dir.writeFile(io, .{ .sub_path = stc, .data = source ++ body ++ "  @save " ++ png ++ "\n" });
    defer dir.deleteFile(io, stc) catch {};
    defer dir.deleteFile(io, png) catch {};
    try run.run(testing.allocator, io, .{}, stc);
    return pixelsOf(testing.allocator, io, png);
}

test "--script: a turned line draws where the turn put it, and an @undo takes it back" {
    const gpa = testing.allocator;
    var threaded = std.Io.Threaded.init(gpa, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const turned = try pixels(io, "turned", "  @line (4,6) (12,6)\n  @rotate-line 1 90 at (4,2)\n");
    defer gpa.free(turned);
    const drawn = try pixels(io, "drawn", "  @line (0,2) (0,10)\n");
    defer gpa.free(drawn);
    try testing.expectEqualSlices(u8, drawn, turned);
    const undone = try pixels(io, "undone", "  @line (4,6) (12,6)\n  @rotate-line 1 90 at (4,2)\n  @undo\n");
    defer gpa.free(undone);
    const plain = try pixels(io, "plain", "  @line (4,6) (12,6)\n");
    defer gpa.free(plain);
    try testing.expectEqualSlices(u8, plain, undone);
}

test "--script: a line the block never drew stops the run" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const dir = std.Io.Dir.cwd();
    const stc = "stencil_rotate_line_missing.stc";
    try dir.writeFile(threaded.io(), .{ .sub_path = stc, .data = source ++ "  @rotate-line 1 90\n  @save stencil_rotate_line_never.png\n" });
    defer dir.deleteFile(threaded.io(), stc) catch {};
    try testing.expect(std.meta.isError(run.run(testing.allocator, threaded.io(), .{}, stc)));
}

test "--script-plan: a turn is one layout carrying every shown line, which one undo step takes back" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var s = try scriptCore.Script.parse("@source a.png:\n  @line (1,1) (2,2)\n  @line (10,5) (20,5)\n  @rotate-line -1 90 at (10,5)\n  @undo\n");
    defer s.deinit();
    var env: sequence.Env = .{ .io = threaded.io() };
    const plans = try sequence.build(arena.allocator(), &env, s, s.block(0).?, "a.png", .{ .w = 40, .h = 30 });
    const acts = plans[0]; // open, the two lines, the turned set, undo
    try testing.expectEqual(@as(usize, 4), acts.len);
    const set = acts[2].object.get("lines").?.array.items;
    try testing.expectEqual(@as(usize, 2), set.len);
    const end = set[1].object.get("points").?.array.items[1].object;
    try testing.expectApproxEqAbs(@as(f64, 10), num(end.get("x").?), 1e-6);
    try testing.expectApproxEqAbs(@as(f64, 15), num(end.get("y").?), 1e-6);
    try testing.expectEqual(@as(i64, 1), acts[3].object.get("steps").?.integer);
}

fn num(v: std.json.Value) f64 {
    return if (v == .integer) @floatFromInt(v.integer) else v.float;
}
