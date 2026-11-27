// A host's judgement of one joining link, its clock the test's own (contracts/pair/pair-contract.md
// §4, §5): a second hello is `badStream`, no hello within `timing.helloTimeoutMs` ends the link, and
// a link the host has no memory to take is closed rather than lost.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const testing = std.testing;

const hello = "{\"v\":1,\"name\":\"Guest\",\"clientId\":\"c_1\",\"secret\":\"s3cret\"}";

test "pair host: a second hello on a welcomed link closes it with badStream" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = threaded.io() };
    defer inbox.deinit();
    const h = try hostMod.Host.create(testing.allocator, threaded.io(), "Host");
    defer h.destroy();
    const g = (try h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "s3cret", false, 0)).?;
    var buf: [128]u8 = undefined;
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = hello }), 1);
    try testing.expect(g.welcomed and !g.ep.closed);
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = hello }), 2);
    try testing.expect(g.ep.closed);
    try testing.expectEqual(config.Close.badStream, g.ep.close_code);
}

test "pair host: a link that sends no hello within timing.helloTimeoutMs is closed, pings or not" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = threaded.io() };
    defer inbox.deinit();
    const h = try hostMod.Host.create(testing.allocator, threaded.io(), "Host");
    defer h.destroy();
    const g = (try h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "s3cret", false, 0)).?;
    const deadline = (config.Timing{}).helloTimeoutMs;
    var buf: [16]u8 = undefined;
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), deadline);
    h.tick(deadline);
    try testing.expect(!g.ep.closed);
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), deadline + 1);
    h.tick(deadline + 1);
    try testing.expect(g.ep.closed and !g.welcomed);
}

test "pair host: a link the host has no memory to take is closed, not lost" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = threaded.io() };
    defer inbox.deinit();
    var failing = std.testing.FailingAllocator.init(testing.allocator, .{});
    const h = try hostMod.Host.create(failing.allocator(), threaded.io(), "Host");
    defer h.destroy();
    failing.fail_index = failing.alloc_index;
    try testing.expectError(error.OutOfMemory, h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "s", false, 0));
    failing.fail_index = std.math.maxInt(usize);
    try testing.expectEqual(@as(usize, 1), inbox.queue.items.len);
    try testing.expectEqual(inboxMod.Kind.closed, inbox.queue.items[0].kind);
    try testing.expectEqual(@as(u32, 2), inbox.queue.items[0].id);
}
