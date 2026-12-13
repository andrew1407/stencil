//! The console's `/script` as one history step: many shapes land as one state, `@undo` inside
//! the script walks its own edits back one by one, `/undo` takes the whole run back, a replacing
//! `@layout` drops the lines placed so far, and an op that cannot resolve stops the run with
//! nothing applied (stc-contract §10).
const std = @import("std");
const console = @import("../../src/console.zig");
const Loaded = @import("console_harness.zig").Loaded;
const testing = std.testing;

test "/script: a run of shapes is one state, and its @undo steps back one shape" {
    var l: Loaded = undefined;
    try l.init("in.png");
    defer l.deinit();
    _ = try console.handle(&l.session, l.io(), "/script @line (0,0) (4,4); @line (1,1) (5,5); @rect (2,2) (6,6); @undo; @crop 25%; @line (0,0) (1,1)");
    try testing.expectEqual(@as(usize, 2), l.session.stateCount());
    const lines = l.session.state().lines();
    try testing.expectEqual(@as(usize, 3), std.mem.count(u8, lines, "\"points\"")); // the @rect was undone
    try testing.expect(std.mem.indexOf(u8, lines, "\"locked\":true") == null);
    try testing.expectEqual(@as(usize, 8), l.session.current().width);
    _ = try console.handle(&l.session, l.io(), "/undo"); // the whole run, in one step
    try testing.expectEqual(@as(usize, 16), l.session.current().width);
    try testing.expectEqualStrings("[]", l.session.state().lines());
}

test "/script: a run past the history cap is still one step, and the edits before it stay" {
    var l: Loaded = undefined;
    try l.init("in.png");
    defer l.deinit();
    _ = try console.handle(&l.session, l.io(), "/script @filter sepia");
    const forty = comptime blk: {
        var s: []const u8 = "";
        for (0..40) |_| s = s ++ "@filter bw; @filter sepia; ";
        break :blk s;
    };
    _ = try console.handle(&l.session, l.io(), "/script " ++ forty ++ "@filter bw");
    try testing.expectEqual(@as(usize, 3), l.session.stateCount());
    try testing.expectEqualStrings("bw", l.session.state().filter_mode);
    _ = try console.handle(&l.session, l.io(), "/undo"); // the whole run, in one step
    try testing.expectEqualStrings("sepia", l.session.state().filter_mode);
    _ = try console.handle(&l.session, l.io(), "/undo");
    try testing.expectEqual(@as(usize, 0), l.session.cursor);
}

test "/script: an op that cannot resolve is reported, and the run takes nothing" {
    var l: Loaded = undefined;
    try l.init("in.png");
    defer l.deinit();
    try testing.expect(!try console.handle(&l.session, l.io(), try l.scratch.line("/script @crop 25%; @layout {s}", .{try l.scratch.at("absent.json")})));
    try testing.expect(std.mem.indexOf(u8, l.cap.text(), "error: the script stopped at op 2") != null);
    try testing.expectEqual(@as(usize, 1), l.session.stateCount());
    try testing.expectEqual(@as(usize, 16), l.session.current().width); // the crop before it was taken back
}

test "/script: a replacing @layout drops the lines placed so far, and its @undo brings them back" {
    var l: Loaded = undefined;
    try l.init("in.png");
    defer l.deinit();
    const doc = try l.scratch.write("replace.json", "{\"lines\":[{\"points\":[{\"x\":1,\"y\":1},{\"x\":9,\"y\":9}],\"color\":\"#0000ff\"}]}");

    _ = try l.run("/script @line (0,0) (4,4); @rect (2,2) (6,6); @layout {s} replace", .{doc});
    const lines = l.session.state().lines();
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, lines, "\"points\"")); // the doc's alone
    try testing.expect(std.mem.indexOf(u8, lines, "#0000ff") != null);

    _ = try console.handle(&l.session, l.io(), "/undo");
    _ = try l.run("/script @line (0,0) (4,4); @layout {s} replace; @undo", .{doc});
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, l.session.state().lines(), "\"points\""));
    try testing.expect(std.mem.indexOf(u8, l.session.state().lines(), "#0000ff") == null); // the @line again
}
