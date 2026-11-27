// What a pairing holds of an invite's secret (contracts/pair/pair-contract.md §5, §9) is wiped before
// its memory goes back: an invite, an answer, a guest, a hello and a code's payload; and an op that
// fails part-way leaves the pairing free for the next (a join, an invite whose code cannot be made).
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const codes = @import("../../src/pair/codes/codes.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const tunnelMod = @import("../../src/pair/guest/tunnel.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const dispatch = @import("../../src/pair/run/dispatch.zig");
const ops = @import("../../src/pair/run/ops.zig");
const Link = @import("../../src/pair/link/link.zig").Link;
const testing = std.testing;

/// A valid `code.secretBytes` secret, base64url, as the marker every freed block is searched for.
const secret = "AAECAwQFBgcICQoLDA0ODw";

/// The testing allocator, which sees each block as it goes back and fails the next allocation once `armed`.
const Spy = struct {
    seen: std.atomic.Value(bool) = .init(false),
    armed: std.atomic.Value(bool) = .init(false),

    fn allocator(self: *Spy) std.mem.Allocator {
        return .{ .ptr = self, .vtable = &.{ .alloc = alloc, .resize = resize, .remap = remap, .free = free } };
    }
    fn alloc(ctx: *anyopaque, len: usize, al: std.mem.Alignment, ra: usize) ?[*]u8 {
        const self: *Spy = @ptrCast(@alignCast(ctx));
        if (self.armed.swap(false, .acq_rel)) return null;
        return testing.allocator.rawAlloc(len, al, ra);
    }
    fn resize(_: *anyopaque, memory: []u8, al: std.mem.Alignment, new_len: usize, ra: usize) bool {
        return testing.allocator.rawResize(memory, al, new_len, ra);
    }
    fn remap(_: *anyopaque, memory: []u8, al: std.mem.Alignment, new_len: usize, ra: usize) ?[*]u8 {
        return testing.allocator.rawRemap(memory, al, new_len, ra);
    }
    fn free(ctx: *anyopaque, memory: []u8, al: std.mem.Alignment, ra: usize) void {
        const self: *Spy = @ptrCast(@alignCast(ctx));
        if (std.mem.indexOf(u8, memory, secret) != null) self.seen.store(true, .release);
        testing.allocator.rawFree(memory, al, ra);
    }
};

fn handshake(id: u32) @import("../../src/pair/link/handshake.zig").Handshake {
    return .{ .id = id, .side = .offer, .gather_deadline = 0, .open_deadline = 0 };
}

test "pair secrets: an invite, an answer and a hello are wiped before their memory goes back" {
    var spy: Spy = .{};
    const a = spy.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const p = try pair.Pairing.create(a, threaded.io(), "Host", .{});
    p.lock();
    for (0..2) |i| {
        const inv = try a.create(pair.pairing.Invite);
        inv.* = .{ .hs = handshake(@intCast(i + 1)), .created = 0 };
        @memcpy(inv.secret_buf[0..secret.len], secret);
        inv.secret_len = secret.len;
        try p.invites.append(a, inv);
    }
    dispatch.dropInvite(p, 0);
    const ans = try a.create(pair.pairing.Answer);
    ans.* = .{ .hs = handshake(9) };
    @memcpy(ans.secret_buf[0..secret.len], secret);
    p.answer = ans;
    p.dropHello(try p.helloJson(secret));
    p.unlock();
    p.destroy();
    try testing.expect(!spy.seen.load(.acquire));
}

test "pair secrets: a hello queued on a link that never took it, and a code's payload, are wiped" {
    var spy: Spy = .{};
    const a = spy.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    const hello = "{\"v\":1,\"name\":\"G\",\"clientId\":\"c\",\"secret\":\"" ++ secret ++ "\"}";
    const stalled = Link{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox, .backlog = config.buffered_high_bytes + 1 };
    const t = try tunnelMod.Tunnel.create(a, stalled, hello, 0);
    try testing.expectEqual(@as(usize, 1), t.ep.outbox.items.len);
    t.destroy();
    var payload = codes.Payload{ .sdp = try a.dupe(u8, "v=0"), .secret = try a.dupe(u8, secret), .name = try a.dupe(u8, "") };
    payload.deinit(a);
    try testing.expect(!spy.seen.load(.acquire));
}

test "pair secrets: a guest's invite secret is wiped once its hello is judged, and with a guest that sent none" {
    var spy: Spy = .{};
    const a = spy.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    const h = try hostMod.Host.create(a, threaded.io(), "Host");
    const judged = (try h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, secret, false, 0)).?;
    _ = (try h.addLink(.{ .id = 3, .body = .{ .loopback = 4 }, .inbox = &inbox }, secret, false, 0)).?;
    var buf: [128]u8 = undefined;
    judged.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = "{\"v\":1,\"name\":\"G\",\"clientId\":\"c\",\"secret\":\"wrong\"}" }), 1);
    try testing.expect(judged.ep.closed and judged.ep.close_code == .badSecret);
    try testing.expectEqual(@as(usize, 0), judged.secret_len);
    for (judged.secret_buf) |b| try testing.expectEqual(@as(u8, 0), b);
    h.destroy();
    try testing.expect(!spy.seen.load(.acquire));
}

test "pair join: a link that cannot be joined leaves the pairing free to join again" {
    var spy: Spy = .{};
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const p = try pair.Pairing.create(spy.allocator(), threaded.io(), "Guest", .{});
    defer p.destroy();
    const link = Link{ .id = p.newId(), .body = .{ .loopback = 77 }, .inbox = &p.inbox };
    spy.armed.store(true, .release);
    try testing.expectError(error.OutOfMemory, p.joinLink(link, "s"));
    try testing.expectEqual(pair.pairing.Role.none, p.status().role);
    try p.joinLink(.{ .id = p.newId(), .body = .{ .loopback = 78 }, .inbox = &p.inbox }, "s");
    try testing.expectEqual(pair.pairing.State.joining, p.status().state);
}

test "pair invite: an invite whose code cannot be made is dropped, so the next one may open" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const p = try pair.Pairing.create(testing.allocator, threaded.io(), "Host", .{});
    defer p.destroy();
    p.lock();
    defer p.unlock();
    const inv = try testing.allocator.create(pair.pairing.Invite);
    var hs = handshake(5);
    hs.sdp = try testing.allocator.dupe(u8, "not an sdp");
    inv.* = .{ .hs = hs, .created = 0 };
    try p.invites.append(testing.allocator, inv);
    try testing.expectError(error.sdp, ops.offerCode(p, inv));
    try testing.expectEqual(@as(usize, 0), p.invites.items.len);
}
