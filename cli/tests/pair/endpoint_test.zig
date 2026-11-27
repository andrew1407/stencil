// One endpoint over a loopback link, its clock the test's own (contracts/pair/pair-contract.md §3–§4):
// a ping answered by one pong, the idle close at `timing.idleTimeoutMs`, a cancelled response ended
// by exactly one empty FIN frame, and a writer whose peer stopped reading or whose backlog passed its
// cap. Lanes: endpoint_lanes_test.zig.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const endpoint = @import("../../src/pair/link/endpoint.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const Role = @import("../../src/pair/wire/reassembler.zig").Role;
const testing = std.testing;

const Heard = struct {
    closed: ?config.Close = null,
    fn message(_: ?*anyopaque, msg: *endpoint.Message) void {
        msg.deinit(testing.allocator);
    }
    fn onClosed(ctx: ?*anyopaque, code: config.Close) void {
        const self: *Heard = @ptrCast(@alignCast(ctx.?));
        self.closed = code;
    }
};

pub const Rig = struct {
    threaded: std.Io.Threaded,
    inbox: inboxMod.Inbox = undefined,
    heard: Heard = .{},
    ep: endpoint.Endpoint = undefined,
    sent: std.ArrayList(inboxMod.Event) = .empty,

    pub fn start(self: *Rig, role: Role) void {
        self.inbox = .{ .gpa = testing.allocator, .io = self.threaded.io() };
        const owner = endpoint.Owner{ .ctx = &self.heard, .message = Heard.message, .closed = Heard.onClosed };
        self.ep = .init(testing.allocator, .{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &self.inbox }, role, .{}, owner, 0);
    }

    /// A reader that stopped taking frames (the link's buffer over its high mark), or took them again.
    pub fn stall(self: *Rig, on: bool) void {
        self.ep.link.backlog = if (on) config.buffered_high_bytes + 1 else 0;
    }

    /// What the endpoint put on its link since the last call, decoded.
    pub fn frames(self: *Rig, out: *[8]frame.Frame) ![]frame.Frame {
        for (self.sent.items) |e| testing.allocator.free(e.bytes);
        self.sent.clearRetainingCapacity();
        self.inbox.drain(&self.sent, 0);
        var n: usize = 0;
        for (self.sent.items) |e| if (e.kind == .message) {
            out[n] = try frame.decode(e.bytes, .{});
            n += 1;
        };
        return out[0..n];
    }

    pub fn stop(self: *Rig) void {
        for (self.sent.items) |e| testing.allocator.free(e.bytes);
        self.sent.deinit(testing.allocator);
        self.ep.deinit();
        self.inbox.deinit();
        self.threaded.deinit();
    }
};

test "pair endpoint: each ping is answered by one pong" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    var buf: [16]u8 = undefined;
    var out: [8]frame.Frame = undefined;
    for (0..2) |_| {
        r.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), 5);
        const got = try r.frames(&out);
        try testing.expectEqual(@as(usize, 1), got.len);
        try testing.expectEqual(config.FrameType.pong, got[0].type);
        try testing.expect(got[0].fin and got[0].payload.len == 0);
    }
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), 6);
    try testing.expectEqual(@as(usize, 0), (try r.frames(&out)).len);
}

test "pair endpoint: silence past timing.idleTimeoutMs closes the link as idle, not a moment sooner" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.guest);
    defer r.stop();
    const t: config.Timing = .{};
    var buf: [16]u8 = undefined;
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), 1000);
    r.ep.tick(1000 + t.idleTimeoutMs);
    try testing.expect(!r.ep.closed);
    r.ep.tick(1000 + t.idleTimeoutMs + 1);
    try testing.expect(r.ep.closed);
    try testing.expectEqual(config.Close.idle, r.ep.close_code);
    try testing.expectEqual(@as(?config.Close, .idle), r.heard.closed);
}

test "pair endpoint: a response cancelled part-way ends with exactly one empty FIN frame" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    // A response whose first 100 bytes have left, as a link over its buffer cap leaves it.
    const body = try testing.allocator.alloc(u8, 4096);
    @memset(body, 'x');
    r.stall(true);
    try testing.expect(r.ep.queue(.response, 3, body));
    r.ep.outbox.items[0].at = 100;
    r.ep.dropResponse(3);
    r.ep.dropResponse(5);
    r.stall(false);
    r.ep.flush();
    var out: [8]frame.Frame = undefined;
    const got = try r.frames(&out);
    try testing.expectEqual(@as(usize, 1), got.len);
    try testing.expectEqual(config.FrameType.response, got[0].type);
    try testing.expectEqual(@as(u32, 3), got[0].stream);
    try testing.expect(got[0].fin and got[0].payload.len == 0);
    try testing.expectEqual(@as(usize, 0), r.ep.outbox.items.len);
}

test "pair endpoint: a ping arriving while a pong waits adds none, and a tick adds no second ping" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    const t: config.Timing = .{};
    var buf: [16]u8 = undefined;
    var out: [8]frame.Frame = undefined;
    r.stall(true);
    for (0..3) |_| r.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), 5);
    r.ep.tick(t.pingIntervalMs);
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), t.pingIntervalMs + 1);
    r.ep.tick(2 * t.pingIntervalMs);
    try testing.expectEqual(@as(usize, 2), r.ep.outbox.items.len);
    try testing.expectEqual(@as(usize, 0), (try r.frames(&out)).len);
    r.stall(false);
    r.ep.flush();
    const got = try r.frames(&out);
    try testing.expectEqual(@as(usize, 2), got.len);
    try testing.expectEqual(config.FrameType.pong, got[0].type);
    try testing.expectEqual(config.FrameType.ping, got[1].type);
    // Once the pong has left, the next ping is answered again.
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), 2 * t.pingIntervalMs + 1);
    try testing.expectEqual(@as(usize, 1), (try r.frames(&out)).len);
}

test "pair endpoint: frames waiting that the link takes none of for timing.idleTimeoutMs close it as idle" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    const t: config.Timing = .{};
    var buf: [16]u8 = undefined;
    r.stall(true);
    try testing.expect(r.ep.queueCopy(.event, 2, "{}"));
    r.ep.tick(1000);
    // The peer still talks, so only its not reading can end the link.
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), 1000 + t.idleTimeoutMs);
    r.ep.tick(1000 + t.idleTimeoutMs);
    try testing.expect(!r.ep.closed);
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), 1000 + t.idleTimeoutMs + 1);
    r.ep.tick(1000 + t.idleTimeoutMs + 1);
    try testing.expect(r.ep.closed);
    try testing.expectEqual(@as(?config.Close, .idle), r.heard.closed);
    try testing.expectEqual(@as(usize, 0), r.ep.outbox.items.len);
}

test "pair endpoint: the stalled writer's clock starts again once the link takes its frames" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    const idle = (config.Timing{}).idleTimeoutMs;
    var buf: [16]u8 = undefined;
    r.stall(true);
    try testing.expect(r.ep.queueCopy(.event, 2, "{}"));
    r.ep.tick(0);
    r.stall(false);
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), idle - 1);
    r.ep.tick(idle - 1);
    try testing.expectEqual(@as(usize, 0), r.ep.outbox.items.len);
    r.stall(true);
    try testing.expect(r.ep.queueCopy(.event, 4, "{}"));
    r.ep.tick(idle + 1);
    r.ep.receive(frame.encodeInto(&buf, .{ .type = .pong }), 2 * idle + 1);
    r.ep.tick(2 * idle + 1);
    try testing.expect(!r.ep.closed);
    r.ep.tick(2 * idle + 2);
    try testing.expect(r.ep.closed and r.ep.close_code == .idle);
}

test "pair endpoint: a host's link whose waiting frames pass caps.maxGuestBytes closes idle, as a stalled writer" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    r.ep.max_waiting = 64;
    r.stall(true);
    try testing.expect(r.ep.queueCopy(.event, 2, "{\"a\":\"" ++ &@as([22]u8, @splat('x')) ++ "\"}"));
    try testing.expect(r.ep.queueCopy(.response, 1, &@as([34]u8, @splat('y'))));
    try testing.expectEqual(@as(usize, 64), r.ep.waiting);
    r.ep.dropResponse(1);
    try testing.expectEqual(@as(usize, 30), r.ep.waiting);
    try testing.expect(r.ep.queueCopy(.event, 4, &@as([34]u8, @splat('z'))));
    try testing.expect(!r.ep.queueCopy(.event, 6, "{}"));
    try testing.expect(r.ep.closed and r.ep.close_code == .idle);
    try testing.expectEqual(@as(usize, 0), r.ep.waiting);
}
