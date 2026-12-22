//! `@tilt` through every script mode: `--script` turns the pixels at their own size with the marks
//! along and an `@undo` takes it back, and `--script-plan` writes the registry's tilt op, the lines
//! drawn turned the way the executor turns them, with the next plan in the frame it leaves.
const std = @import("std");
const testing = std.testing;

const run = @import("../../src/script/run.zig");
const plan = @import("../../src/script/plan.zig");
const scriptCore = @import("../../src/script/core.zig");
const sequence = @import("../../src/script/plan/sequence.zig");
const pixelsOf = @import("pixels.zig").pixelsOf;

test "--script: a tilt keeps the size, clears the corners, and an @undo takes it back" {
    const gpa = testing.allocator;
    var threaded = std.Io.Threaded.init(gpa, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const stc = "stencil_script_tilt.stc";
    const tilted = "stencil_script_tilt_one.png";
    const undone = "stencil_script_tilt_two.png";
    const plain = "stencil_script_tilt_three.png";
    try dir.writeFile(io, .{ .sub_path = stc, .data = "@source ../common/samples/sample.png:\n" ++
        "    @tilt 30 at (50%, 50%)\n    @save " ++ tilted ++ "\n    @undo\n    @save " ++ undone ++ "\n" ++
        "@source ../common/samples/sample.png:\n    @save " ++ plain ++ "\n" });
    defer dir.deleteFile(io, stc) catch {};
    defer dir.deleteFile(io, tilted) catch {};
    defer dir.deleteFile(io, undone) catch {};
    defer dir.deleteFile(io, plain) catch {};
    try run.run(gpa, io, .{}, stc);

    const t = try pixelsOf(gpa, io, tilted);
    defer gpa.free(t);
    const u = try pixelsOf(gpa, io, undone);
    defer gpa.free(u);
    const p = try pixelsOf(gpa, io, plain);
    defer gpa.free(p);
    try testing.expectEqual(@as(usize, 16 * 12 * 4), t.len); // the sample's own 16x12
    try testing.expectEqual(@as(u8, 0), t[3]); // the top-left corner the turn uncovered
    try testing.expectEqualSlices(u8, p, u);
}

test "--script: two tilts compose into one turn of the picture, as the editors compose them" {
    const gpa = testing.allocator;
    var threaded = std.Io.Threaded.init(gpa, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const stc = "stencil_script_tilt_pair.stc";
    const two = "stencil_script_tilt_pair_two.png";
    const one = "stencil_script_tilt_pair_one.png";
    try dir.writeFile(io, .{ .sub_path = stc, .data = "@source ../common/samples/sample.png:\n" ++
        "    @tilt 10\n    @filter bw\n    @tilt 20\n    @save " ++ two ++ "\n" ++
        "@source ../common/samples/sample.png:\n    @tilt 30\n    @filter bw\n    @save " ++ one ++ "\n" });
    defer dir.deleteFile(io, stc) catch {};
    defer dir.deleteFile(io, two) catch {};
    defer dir.deleteFile(io, one) catch {};
    try run.run(gpa, io, .{}, stc);

    const a = try pixelsOf(gpa, io, two);
    defer gpa.free(a);
    const b = try pixelsOf(gpa, io, one);
    defer gpa.free(b);
    try testing.expectEqualSlices(u8, b, a); // resampled once, not twice
}

test "--script-plan: a tilt is the registry's op, x/y only when the script named a pivot" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var s = try scriptCore.Script.parse("@source a.png:\n  @line (10,5) (20,5)\n  @tilt 90 at (10,5)\n  @tilt -7.5\n");
    defer s.deinit();
    var env: sequence.Env = .{ .io = threaded.io() };
    const plans = try sequence.build(arena.allocator(), &env, s, s.block(0).?, "a.png", .{ .w = 40, .h = 30 });
    try testing.expectEqual(@as(usize, 2), plans.len); // each tilt ends its plan
    const first = plans[0];
    try testing.expectEqualStrings("layout", first[1].object.get("op").?.string);
    const tilt = first[2].object;
    try testing.expectEqualStrings("tilt", tilt.get("op").?.string);
    try testing.expectEqual(@as(i64, 90), tilt.get("degrees").?.integer);
    try testing.expectEqual(@as(i64, 10), tilt.get("x").?.integer);
    const bare = plans[1][0].object;
    try testing.expectEqual(@as(f64, -7.5), bare.get("degrees").?.float);
    try testing.expect(bare.get("x") == null and bare.get("y") == null);
}

test "--script-plan: a later layout carries the lines as the tilt left them" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var s = try scriptCore.Script.parse("@source a.png:\n  @line (10,5) (20,5)\n  @tilt 90 at (10,5)\n  @line (1,1) (2,2)\n");
    defer s.deinit();
    var env: sequence.Env = .{ .io = threaded.io() };
    const plans = try sequence.build(arena.allocator(), &env, s, s.block(0).?, "a.png", .{ .w = 40, .h = 30 });
    const lines = plans[1][0].object.get("lines").?.array.items;
    const pts = lines[0].object.get("points").?.array.items;
    // (20,5) about (10,5) by 90° clockwise (y down) is (10,15).
    try testing.expectApproxEqAbs(@as(f64, 10), num(pts[1].object.get("x").?), 1e-6);
    try testing.expectApproxEqAbs(@as(f64, 15), num(pts[1].object.get("y").?), 1e-6);
}

test "--script-plan: a pivot after a crop is written in the plan's frame, as its lines are" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var s = try scriptCore.Script.parse("@source a.png:\n  @crop 20%\n  @line (10,5) (20,5)\n  @tilt 90 at (10,5)\n");
    defer s.deinit();
    var env: sequence.Env = .{ .io = threaded.io() };
    const plans = try sequence.build(arena.allocator(), &env, s, s.block(0).?, "a.png", .{ .w = 40, .h = 30 });
    var at: ?std.json.ObjectMap = null;
    var first: ?std.json.ObjectMap = null;
    for (plans[0]) |act| {
        const op = act.object.get("op").?.string;
        if (std.mem.eql(u8, op, "tilt")) at = act.object;
        if (std.mem.eql(u8, op, "layout")) first = act.object.get("lines").?.array.items[0].object.get("points").?.array.items[0].object;
    }
    try testing.expect(num(first.?.get("x").?) > 10); // the crop moved the plan's origin
    try testing.expectApproxEqAbs(num(first.?.get("x").?), num(at.?.get("x").?), 1e-9);
    try testing.expectApproxEqAbs(num(first.?.get("y").?), num(at.?.get("y").?), 1e-9);
}

fn num(v: std.json.Value) f64 {
    return switch (v) {
        .integer => |i| @floatFromInt(i),
        .float => |f| f,
        else => std.math.nan(f64),
    };
}

test {
    _ = plan;
}
