// What every peer holds of the other (contracts/pair/pair-contract.md §4): all guests' unfinished
// requests share one `caps.maxGuestBytes`, the link holding most closed past it; a guest's unfinished
// responses hold as much; and JSON nested past `caps.maxJsonDepth` ends a link before it is parsed.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const reassembler = @import("../../src/pair/wire/reassembler.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const access = @import("../../src/pair/host/access.zig");
const rig = @import("rig.zig");
const testing = std.testing;

const a = testing.allocator;
const hello = rig.helloJson("G", "c", "s");
const head = "{\"method\":\"POST\",\"path\":\"/projects/p1/files/result\",\"query\":\"\",\"headers\":{}}";

/// A request's first frame on `stream`, its head and `n` body bytes, FIN held back.
fn opening(buf: []u8, stream: u32, n: usize) ![]u8 {
    const body = try frame.streamBody(a, head, buf[1024..][0..n]);
    defer a.free(body);
    return frame.encodeInto(buf, .{ .type = .request, .stream = stream, .fin = false, .payload = body });
}

const Rig = struct {
    base: rig.HostRig = undefined,
    h: *hostMod.Host = undefined,
    g: [3]*hostMod.Guest = undefined,

    /// A host whose guests' requests share `cap` bytes, and three welcomed editors.
    fn start(self: *Rig, cap: usize) !void {
        try self.base.start();
        self.h = self.base.h;
        self.h.store.caps.maxGuestBytes = cap;
        for (&self.g, 0..) |*g, i| {
            g.* = try self.base.guest(@intCast(2 * i + 1), "s", false);
            rig.sayHello(g.*, hello);
            try testing.expect(access.set(self.h, &rig.codeOf(@intCast(2 * i + 1)), .edit) != null);
        }
    }

    fn stop(self: *Rig) void {
        self.base.stop();
    }
};

test "pair host: guests' unfinished requests share caps.maxGuestBytes, the link holding most closed past it" {
    var r: Rig = .{};
    try r.start(3000);
    defer r.stop();
    var buf: [4096]u8 = @splat(7);
    r.g[0].ep.receive(try opening(&buf, 1, 1500), 2);
    r.g[1].ep.receive(try opening(&buf, 1, 500), 2);
    const held = r.g[0].ep.rx.held + r.g[1].ep.rx.held;
    try testing.expectEqual(held, r.h.pool.held);
    // The third guest's request crosses the cap: the first holds most, so it goes and the third stays.
    r.g[2].ep.receive(try opening(&buf, 1, 3000 - held + 1 - head.len - 4), 2);
    try testing.expect(r.g[0].ep.closed and r.g[0].ep.close_code == .bodyTooLarge);
    try testing.expect(!r.g[1].ep.closed and !r.g[2].ep.closed);
    try testing.expectEqual(r.g[1].ep.rx.held + r.g[2].ep.rx.held, r.h.pool.held);
    // Now the crossing link holds most: it is the one that ends.
    r.g[2].ep.receive(frame.encodeInto(&buf, .{ .type = .request, .stream = 1, .fin = false, .payload = buf[2048..][0..2000] }), 3);
    try testing.expect(r.g[2].ep.closed and r.g[2].ep.close_code == .bodyTooLarge and !r.g[1].ep.closed);
    try testing.expectEqual(r.g[1].ep.rx.held, r.h.pool.held);
}

test "pair host: on a tie with another link, the crossing link is the one closed" {
    var r: Rig = .{};
    try r.start(2 * (4 + head.len + 101) - 1);
    defer r.stop();
    var buf: [4096]u8 = @splat(7);
    r.g[0].ep.receive(try opening(&buf, 1, 101), 2);
    r.g[1].ep.receive(try opening(&buf, 1, 101), 2);
    try testing.expect(r.g[1].ep.closed and !r.g[0].ep.closed);
    try testing.expectEqual(r.g[0].ep.rx.held, r.h.pool.held);
}

test "pair link: a request head nested past caps.maxJsonDepth closes badHead once whole, before its body" {
    var rx = reassembler.Reassembler{ .gpa = a, .role = .host, .caps = .{ .maxJsonDepth = 2 } };
    defer rx.deinit();
    var buf: [256]u8 = undefined;
    const deep = "{\"method\":\"GET\",\"path\":\"/\",\"query\":\"\",\"headers\":{},\"x\":[[1]]}";
    const body = try frame.streamBody(a, deep, "more to come");
    defer a.free(body);
    try testing.expectError(error.badHead, rx.push(frame.encodeInto(&buf, .{ .type = .request, .stream = 1, .fin = false, .payload = body })));
    var guest = reassembler.Reassembler{ .gpa = a, .role = .guest, .caps = .{ .maxJsonDepth = 2 } };
    defer guest.deinit();
    try testing.expectError(error.badJson, guest.push(frame.encodeInto(&buf, .{ .type = .event, .stream = 2, .payload = "{\"a\":{\"b\":{}}}" })));
}

test "pair link: a request head with a lone surrogate's escape is read as a JavaScript host reads it" {
    var rx = reassembler.Reassembler{ .gpa = a, .role = .host };
    defer rx.deinit();
    var buf: [256]u8 = undefined;
    const lone = "{\"method\":\"GET\",\"path\":\"/projects\",\"query\":\"q=\\ud83d\",\"headers\":{}}";
    const body = try frame.streamBody(a, lone, "");
    defer a.free(body);
    var msg = (try rx.push(frame.encodeInto(&buf, .{ .type = .request, .stream = 1, .payload = body }))).?;
    defer msg.deinit(a);
    try testing.expectEqualStrings("q=\u{fffd}", msg.str("query").?);
}

fn awaitingAll(_: ?*anyopaque, _: u32) bool {
    return true;
}

test "pair link: a guest's unfinished responses hold caps.maxGuestBytes together, one byte more is bodyTooLarge" {
    const opened = try frame.streamBody(a, "{\"status\":200,\"headers\":{}}", &@as([300]u8, @splat(1)));
    defer a.free(opened);
    var pool = reassembler.Pool{ .cap = 2 * opened.len };
    var rx = reassembler.Reassembler{ .gpa = a, .role = .guest, .pool = &pool, .hooks = .{ .awaiting = awaitingAll } };
    defer rx.deinit();
    var buf: [512]u8 = undefined;
    _ = try rx.push(frame.encodeInto(&buf, .{ .type = .response, .stream = 1, .fin = false, .payload = opened }));
    _ = try rx.push(frame.encodeInto(&buf, .{ .type = .response, .stream = 3, .fin = false, .payload = opened }));
    try testing.expectEqual(pool.cap, pool.held);
    try testing.expectError(error.bodyTooLarge, rx.push(frame.encodeInto(&buf, .{ .type = .response, .stream = 3, .fin = false, .payload = "x" })));
    rx.clear();
    try testing.expectEqual(@as(usize, 0), pool.held);
}

test "pair link: a message whose last copy cannot be made frees what it gathered" {
    var failing = std.testing.FailingAllocator.init(std.testing.allocator, .{});
    var r = reassembler.Reassembler{ .gpa = failing.allocator(), .role = .guest };
    defer r.deinit();
    var buf: [64]u8 = undefined;
    try testing.expect(try r.push(frame.encodeInto(&buf, .{ .type = .event, .stream = 2, .fin = false, .payload = "{\"a\":1}" })) == null);
    failing.fail_index = failing.alloc_index;
    failing.resize_fail_index = failing.resize_index;
    try testing.expectError(error.OutOfMemory, r.push(frame.encodeInto(&buf, .{ .type = .event, .stream = 2 })));
}
