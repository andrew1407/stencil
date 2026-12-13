// A guest holds its own requests to `caps.maxStreams` (contracts/pair/pair-contract.md §4): one more
// is `Busy` until a response's last frame, or the FIN that ends a cancelled one, has come.
const std = @import("std");
const frame = @import("../../src/pair/wire/frame.zig");
const tunnelMod = @import("../../src/pair/guest/tunnel.zig");
const inboxMod = @import("../../src/pair/link/inbox.zig");
const testing = std.testing;

test "pair tunnel: a request past maxStreams waits, a cancelled one counting until its FIN" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = threaded.io() };
    defer inbox.deinit();
    const t = try tunnelMod.Tunnel.create(testing.allocator, .{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "{}", 0);
    defer t.destroy();
    t.welcomed = true;
    t.ep.rx.caps.maxStreams = 2;
    var calls: [3]tunnelMod.Call = @splat(.{});
    try t.start(&calls[0], "GET", "/projects", "", &.{}, "");
    try t.start(&calls[1], "GET", "/projects", "", &.{}, "");
    try testing.expectError(error.Busy, t.start(&calls[2], "GET", "/projects", "", &.{}, ""));
    t.abandon(&calls[0]);
    try testing.expectError(error.Busy, t.start(&calls[2], "GET", "/projects", "", &.{}, ""));
    var buf: [16]u8 = undefined;
    t.ep.receive(frame.encodeInto(&buf, .{ .type = .response, .stream = calls[0].stream }), 1);
    try testing.expect(!t.ep.closed);
    try t.start(&calls[2], "GET", "/projects", "", &.{}, "");
    try testing.expectEqual(@as(usize, 2), t.inFlight());
}
