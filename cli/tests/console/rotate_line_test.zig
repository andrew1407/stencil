// Integration: console /rotate-line turns the one line it names about its own centre or a pixel,
// stopping at the picture's edge; /undo brings it back, a missing line or a bad argument records
// nothing, and `/script` runs @rotate-line the same way as one undoable run.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const Capture = @import("console_harness.zig").Capture;
const Scratch = @import("console_harness.zig").Scratch;
const layoutJson = @import("../../src/console/session/layoutJson.zig");
const testing = std.testing;

const two = "{\"lines\":[{\"points\":[{\"x\":50,\"y\":40},{\"x\":90,\"y\":40}]},{\"points\":[{\"x\":10,\"y\":20},{\"x\":30,\"y\":20}]}]}";

const Rig = struct {
    threaded: std.Io.Threaded,
    scratch: Scratch,
    cap: Capture,
    session: console.Session,

    fn init(self: *Rig) !void {
        const a = testing.allocator;
        self.threaded = std.Io.Threaded.init(a, .{});
        self.scratch = try Scratch.init(self.threaded.io());
        self.cap = Capture.init(a);
        self.cap.install();
        self.session = .{ .gpa = a };
        try self.run("/blank 100 60 white");
        try self.run(try self.scratch.line("/apply {s}", .{try self.scratch.write("lines.json", two)}));
    }

    fn deinit(self: *Rig) void {
        self.session.deinit();
        logo.clearSink();
        self.cap.deinit();
        self.scratch.deinit();
        self.threaded.deinit();
    }

    fn run(self: *Rig, line: []const u8) !void {
        _ = try console.handle(&self.session, self.threaded.io(), line);
    }

    /// The points of every drawn line, in order.
    fn shows(self: *Rig, want: []const f64) !void {
        const got = try layoutJson.linePointsAlloc(testing.allocator, self.session.state().lines());
        defer testing.allocator.free(got);
        try testing.expectEqual(want.len, got.len);
        for (want, got) |w, g| try testing.expectApproxEqAbs(w, g, 1e-9);
    }

    fn said(self: *Rig, text: []const u8) !void {
        try testing.expect(std.mem.indexOf(u8, self.cap.text(), text) != null);
    }
};

test "console: /rotate-line turns one line and leaves the other, /undo brings it back" {
    var rig: Rig = undefined;
    try rig.init();
    defer rig.deinit();
    const before = try testing.allocator.dupe(u8, rig.session.state().lines());
    defer testing.allocator.free(before);

    try rig.run("/rotate-line -1 90 10 20");
    try rig.said("rotated line -1 by 90°");
    try rig.shows(&.{ 50, 40, 90, 40, 10, 20, 10, 40 }); // (30,20) about (10,20) by 90° cw; the first line stays
    try rig.run("/undo");
    try testing.expectEqualStrings(before, rig.session.state().lines());
}

test "console: the edge stops /rotate-line short; a missing line or a bad argument records nothing" {
    var rig: Rig = undefined;
    try rig.init();
    defer rig.deinit();
    try rig.run("/rotate-line 1 45 50 40");
    try rig.said("rotated line 1 by 30° (stopped at the edge)");
    const states = rig.session.stateCount();
    try rig.run("/rotate-line 3 10");
    try rig.said("there is no line 3 — the picture has 2");
    for ([_][]const u8{ "", " 1", " 0 30", " 1.5 30", " 1 400", " 1 x", " 1 30 5", " 1 30 5 5 5" }) |bad| {
        var buf: [64]u8 = undefined;
        try rig.run(try std.fmt.bufPrint(&buf, "/rotate-line{s}", .{bad}));
    }
    try testing.expectEqual(states, rig.session.stateCount());
    try rig.said("rotate-line takes a line and degrees — e.g. '/rotate-line 1 30', '/rotate-line -1 90 120 80'");
}

test "console: /script runs @rotate-line on a line drawn or already there, and an @undo counts it" {
    var rig: Rig = undefined;
    try rig.init();
    defer rig.deinit();
    try rig.run("/script @line (40,10) (60,10);@rotate-line -1 90;@rotate-line 2 90 at (10,20);@undo");
    // The drawn line turned about its centre (50,10); the second line's own turn is undone.
    try rig.shows(&.{ 50, 40, 90, 40, 10, 20, 30, 20, 50, 0, 50, 20 });
    const states = rig.session.stateCount();
    try rig.run("/script @filter bw;@rotate-line 9 90");
    try rig.said("there is no line 9");
    try testing.expectEqual(states, rig.session.stateCount());
}
