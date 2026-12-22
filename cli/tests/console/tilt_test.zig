// Integration: console /tilt turns the picture at its own size and the drawn lines with it, the
// angle stopping at the picture's edge; /undo brings both back, a bad argument is the usage line,
// the turn reaches the layout as `imageTurn`, and the op plan's tilt runs the same path.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const core = @import("../../src/core.zig");
const layout_mod = @import("../../src/media/layout.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const Capture = @import("console_harness.zig").Capture;
const Scratch = @import("console_harness.zig").Scratch;
const checks = @import("line_checks.zig");
const testing = std.testing;

test "console: /tilt turns the view and its lines, /undo turns both back, the layout carries it" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var scratch = try Scratch.init(io);
    defer scratch.deinit();
    const apply = try scratch.line("/apply {s}", .{try scratch.write("lines.json", "{\"lines\":[{\"points\":[{\"x\":8,\"y\":6},{\"x\":10,\"y\":6}],\"color\":\"#00ff00\"}]}")});
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();

    var session = console.Session{ .gpa = a };
    defer session.deinit();
    _ = try console.handle(&session, io, "/blank 16 12 red");
    _ = try console.handle(&session, io, apply);
    const before = try a.dupe(u8, session.state().lines());
    defer a.free(before);

    _ = try console.handle(&session, io, "/tilt 90 8 6");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "tilted 90°") != null);
    try testing.expect(checks.has(&session, "{\"x\":8,\"y\":8}")); // (10,6) about (8,6) by 90° cw
    try testing.expectEqual(@as(usize, 16), session.current().width);
    try testing.expectEqual(@as(u8, 0), session.current().pixels[3]); // an uncovered corner
    try testing.expectApproxEqAbs(@as(f64, 90), session.state().turn.degrees, 1e-9);
    const layout = try session.currentLayoutJson();
    defer a.free(layout);
    try testing.expect(std.mem.indexOf(u8, layout, ",\"imageTurn\":{\"degrees\":90,") != null);

    _ = try console.handle(&session, io, "/undo");
    try testing.expectEqualStrings(before, session.state().lines());
    try testing.expect(!core.turn.isTurned(session.state().turn));
    try testing.expectEqual(@as(u8, 255), session.current().pixels[3]);
}

test "console: the edge stops /tilt short and says so; a bad argument prints the usage" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var scratch = try Scratch.init(io);
    defer scratch.deinit();
    const apply = try scratch.line("/apply {s}", .{try scratch.write("lines.json", "{\"lines\":[{\"points\":[{\"x\":50,\"y\":40},{\"x\":90,\"y\":40}]}]}")});
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();

    var session = console.Session{ .gpa = a };
    defer session.deinit();
    _ = try console.handle(&session, io, "/blank 100 60 white");
    _ = try console.handle(&session, io, apply);
    _ = try console.handle(&session, io, "/tilt 45 50 40");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "tilted 30° (stopped at the edge)") != null);
    const states = session.stateCount();
    for ([_][]const u8{ "/tilt", "/tilt x", "/tilt 5 1", "/tilt 400", "/tilt 5 1 2 3" }) |bad| {
        _ = try console.handle(&session, io, bad);
    }
    try testing.expectEqual(states, session.stateCount());
    try testing.expect(std.mem.indexOf(u8, cap.text(), "tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'") != null);
}

test "op plan: tilt runs the /tilt path and records the frame step a later layout follows" {
    const a = testing.allocator;
    var session = try fixture.testSession(a);
    defer session.deinit();
    var quiet: u8 = 0;
    logo.setSink(fixture.swallowPrint, &quiet);
    defer logo.clearSink();
    var steps: std.ArrayList(layout_mod.FrameStep) = .empty;
    defer steps.deinit(a);
    var edited = false;
    try testing.expect(fixture.applyOne(&session, .{ .tilt = .{ .degrees = 7.5, .at = .{ 1, 1 } } }, &edited, &steps));
    try testing.expect(edited);
    try testing.expectEqual(@as(f64, 7.5), steps.items[0].turn.degrees);
    try testing.expectEqual(@as(f64, 1), steps.items[0].turn.px);
    try testing.expectApproxEqAbs(@as(f64, 7.5), session.state().turn.degrees, 1e-9);
}

test "op plan: a tilt's pivot maps through the plan's earlier frame steps (llm-contract §1)" {
    const a = testing.allocator;
    var session = try fixture.testSession(a);
    defer session.deinit();
    var quiet: u8 = 0;
    logo.setSink(fixture.swallowPrint, &quiet);
    defer logo.clearSink();
    var steps: std.ArrayList(layout_mod.FrameStep) = .empty;
    defer steps.deinit(a);
    try steps.append(a, .{ .crop = .{ .x = 3, .y = 2 } }); // as an earlier plan crop records it
    var edited = false;
    try testing.expect(fixture.applyOne(&session, .{ .tilt = .{ .degrees = 5, .at = .{ 4, 3 } } }, &edited, &steps));
    try testing.expectEqual(@as(f64, 1), steps.items[1].turn.px);
    try testing.expectEqual(@as(f64, 1), steps.items[1].turn.py);
}
