// The one-shot --tilt: after the rotation the picture turns at its own size with transparent
// corners, --tilt-at moves the pivot, a --layout-frame source line both turns along and stops the
// angle; the flag errors are the `error:` lines pystencil prints too.
const std = @import("std");
const pipeline = @import("../../src/pipeline.zig");
const projectCli = @import("../../src/project/cli.zig");
const parser = @import("../../src/params/parse.zig");
const args = @import("../../src/args.zig");
const logo = @import("../../src/app/logo.zig");
const pixelsOf = @import("../script/pixels.zig").pixelsOf;
const Capture = @import("../../src/console/llm/fixture.zig").Capture;
const testing = std.testing;

fn alpha(px: []const u8, w: usize, x: usize, y: usize) u8 {
    return px[(y * w + x) * 4 + 3];
}

test "one-shot: --tilt after -r keeps the rotated size and clears the corners; --tilt-at moves the pivot" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const out = "stencil_tilt_run.png";
    defer std.Io.Dir.cwd().deleteFile(io, out) catch {};

    const argv = [_][:0]const u8{ "--blank", "40", "20", "white", "-r", "1", "--tilt", "30", out };
    try pipeline.run(a, io, try parser.parse(&argv));
    const px = try pixelsOf(a, io, out);
    defer a.free(px);
    try testing.expectEqual(@as(usize, 20 * 40 * 4), px.len); // 20x40 after the quarter turn
    try testing.expectEqual(@as(u8, 0), alpha(px, 20, 0, 0));
    try testing.expectEqual(@as(u8, 255), alpha(px, 20, 10, 20));

    // About the top-left corner by 90° the picture swings left: the right half is uncovered.
    const at = [_][:0]const u8{ "--blank", "40", "20", "white", "--tilt", "90", "--tilt-at", "0,0", out };
    try pipeline.run(a, io, try parser.parse(&at));
    const turned = try pixelsOf(a, io, out);
    defer a.free(turned);
    try testing.expectEqual(@as(u8, 0), alpha(turned, 40, 30, 10));
}

test "one-shot: a source-frame layout line stops the tilt and turns along; a current one does neither" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const lay = "stencil_tilt_run.json";
    const src_out = "stencil_tilt_run_source.png";
    const cur_out = "stencil_tilt_run_current.png";
    defer dir.deleteFile(io, lay) catch {};
    defer dir.deleteFile(io, src_out) catch {};
    defer dir.deleteFile(io, cur_out) catch {};
    try dir.writeFile(io, .{ .sub_path = lay, .data = "{\"lines\":[{\"points\":[{\"x\":50,\"y\":40},{\"x\":90,\"y\":40}],\"color\":\"#ff0000\",\"thickness\":3,\"pointSize\":0}]}" });

    const s = [_][:0]const u8{ "--blank", "100", "60", "white", "--tilt", "45", "--tilt-at", "50,40", "-l", lay, "--layout-frame", "source", src_out };
    try pipeline.run(a, io, try parser.parse(&s));
    const c = [_][:0]const u8{ "--blank", "100", "60", "white", "--tilt", "45", "--tilt-at", "50,40", "-l", lay, cur_out };
    try pipeline.run(a, io, try parser.parse(&c));
    const sp = try pixelsOf(a, io, src_out);
    defer a.free(sp);
    const cp = try pixelsOf(a, io, cur_out);
    defer a.free(cp);
    // The current-frame line is drawn as given, flat along y = 40; the source one is turned 30° off it.
    const flat = (40 * 100 + 85) * 4;
    try testing.expect(cp[flat] > 200 and cp[flat + 1] < 80);
    try testing.expect(!(sp[flat] > 200 and sp[flat + 1] < 80));
    // A 30° turn (stopped) uncovers less of the top-left corner than the 45° the current run took.
    try testing.expect(alpha(sp, 100, 6, 0) > alpha(cp, 100, 6, 0) or alpha(cp, 100, 6, 0) == 0);
}

test "project mode: a source-frame layout stops the tilt as one-shot does, not flattened onto the edge" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const lay = "stencil_tilt_proj.json";
    const one_out = "stencil_tilt_proj_oneshot.png";
    const proj_out = "stencil_tilt_proj_session.png";
    defer dir.deleteFile(io, lay) catch {};
    defer dir.deleteFile(io, one_out) catch {};
    defer dir.deleteFile(io, proj_out) catch {};
    try dir.writeFile(io, .{ .sub_path = lay, .data = "{\"lines\":[{\"points\":[{\"x\":50,\"y\":40},{\"x\":90,\"y\":40}],\"color\":\"#ff0000\",\"thickness\":3,\"pointSize\":0}]}" });

    const one = [_][:0]const u8{ "--blank", "100", "60", "white", "--tilt", "45", "--tilt-at", "50,40", "-l", lay, "--layout-frame", "source", one_out };
    try pipeline.run(a, io, try parser.parse(&one));
    const proj = [_][:0]const u8{ "--blank", "100", "60", "white", "--tilt", "45", "--tilt-at", "50,40", "-l", lay, "--layout-frame", "source", proj_out };
    try projectCli.runOneShot(a, io, try parser.parse(&proj));
    const op = try pixelsOf(a, io, one_out);
    defer a.free(op);
    const pp = try pixelsOf(a, io, proj_out);
    defer a.free(pp);
    // The line's far end, turned the stopped 30° about (50,40), sits near (84.6, 60) — not on y = 40.
    const flat = (40 * 100 + 85) * 4;
    try testing.expect(!(pp[flat] > 200 and pp[flat + 1] < 80));
    try testing.expectEqualSlices(u8, op, pp); // the same stopped angle, the same line
}

test "one-shot and project mode: under --layout-frame source --tilt-at is a source point, mapped through the crop" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const lay = "stencil_tilt_at_source.json";
    const src_out = "stencil_tilt_at_source.png";
    const cur_out = "stencil_tilt_at_current.png";
    const proj_out = "stencil_tilt_at_project.png";
    defer dir.deleteFile(io, lay) catch {};
    defer dir.deleteFile(io, src_out) catch {};
    defer dir.deleteFile(io, cur_out) catch {};
    defer dir.deleteFile(io, proj_out) catch {};
    try dir.writeFile(io, .{ .sub_path = lay, .data = "{\"lines\":[]}" });

    // x 70 in the source is x 50 once the crop drops the left 20 px.
    const s = [_][:0]const u8{ "--blank", "100", "60", "white", "-c", "x1=20px", "--tilt", "30", "--tilt-at", "70,30", "-l", lay, "--layout-frame", "source", src_out };
    try pipeline.run(a, io, try parser.parse(&s));
    const p = [_][:0]const u8{ "--blank", "100", "60", "white", "-c", "x1=20px", "--tilt", "30", "--tilt-at", "70,30", "-l", lay, "--layout-frame", "source", proj_out };
    try projectCli.runOneShot(a, io, try parser.parse(&p));
    const c = [_][:0]const u8{ "--blank", "100", "60", "white", "-c", "x1=20px", "--tilt", "30", "--tilt-at", "50,30", "-l", lay, cur_out };
    try pipeline.run(a, io, try parser.parse(&c));
    const sp = try pixelsOf(a, io, src_out);
    defer a.free(sp);
    const pp = try pixelsOf(a, io, proj_out);
    defer a.free(pp);
    const cp = try pixelsOf(a, io, cur_out);
    defer a.free(cp);
    try testing.expectEqualSlices(u8, cp, sp);
    try testing.expectEqualSlices(u8, cp, pp);
}

test "one-shot and project mode: a source point the crop leaves out lands on the edge, then turns" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const lay = "stencil_tilt_outside.json";
    const one_out = "stencil_tilt_outside_oneshot.png";
    const proj_out = "stencil_tilt_outside_project.png";
    defer dir.deleteFile(io, lay) catch {};
    defer dir.deleteFile(io, one_out) catch {};
    defer dir.deleteFile(io, proj_out) catch {};
    // x 5 is 15 px left of the cropped picture: clamped to its edge before the tilt turns it.
    try dir.writeFile(io, .{ .sub_path = lay, .data = "{\"lines\":[{\"points\":[{\"x\":5,\"y\":30},{\"x\":60,\"y\":30}],\"color\":\"#ff0000\",\"thickness\":3,\"pointSize\":0}]}" });
    const one = [_][:0]const u8{ "--blank", "100", "60", "white", "-c", "x1=20px", "--tilt", "10", "-l", lay, "--layout-frame", "source", one_out };
    try pipeline.run(a, io, try parser.parse(&one));
    const proj = [_][:0]const u8{ "--blank", "100", "60", "white", "-c", "x1=20px", "--tilt", "10", "-l", lay, "--layout-frame", "source", proj_out };
    try projectCli.runOneShot(a, io, try parser.parse(&proj));
    const op = try pixelsOf(a, io, one_out);
    defer a.free(op);
    const pp = try pixelsOf(a, io, proj_out);
    defer a.free(pp);
    try testing.expectEqualSlices(u8, pp, op);
}

test "argv: the tilt errors name the flag and what it got" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    const bad = [_][]const [:0]const u8{
        &.{ "--blank", "--tilt", "400", "o.png" },
        &.{ "--blank", "--tilt", "5", "--tilt-at", "1;2", "o.png" },
        &.{ "--blank", "--tilt-at", "1,2", "o.png" },
    };
    for (bad) |argv| try testing.expect(std.meta.isError(parser.parse(argv)));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "--tilt expects degrees in [-360, 360], got '400'") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "--tilt-at expects <x>,<y> in pixels, got '1;2'") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "--tilt-at needs --tilt") != null);
}

test {
    _ = args;
}
