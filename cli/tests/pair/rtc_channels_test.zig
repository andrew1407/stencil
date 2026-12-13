// The one channel a link is (contracts/pair/pair-contract.md §2), over real WebRTC on 127.0.0.1: a
// channel either end opens under another label, and a second under the pairing's own, are deleted by
// the other end — the opener hears each close — and the pairing goes on over the first. Skips without -Dpair.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const Deadline = @import("rig.zig").Deadline;
const testing = std.testing;

var closed = [2]std.atomic.Value(bool){ .init(false), .init(false) };

fn onClosed(_: c_int, ptr: ?*anyopaque) callconv(.c) void {
    closed[@intFromPtr(ptr) - 1].store(true, .release);
}

/// A channel on one end of the connection that carries the link, watched for its close.
fn spare(pc: c_int, label: [*:0]const u8, slot: usize) c_int {
    const dc = pair.rtc.rtcCreateDataChannel(pc, label);
    pair.rtc.rtcSetUserPointer(dc, @ptrFromInt(slot + 1));
    _ = pair.rtc.rtcSetClosedCallback(dc, onClosed);
    return dc;
}

const End = enum { host, guest };

/// Pairs a host and a guest, then opens two spare channels from `from`: the other end must delete both.
fn sparesDeleted(from: End) !void {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    for (&closed) |*c| c.store(false, .release);
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const host = try pair.Pairing.create(testing.allocator, io, "Host", .{ .bind = "127.0.0.1" });
    defer host.destroy();
    const guest = try pair.Pairing.create(testing.allocator, io, "Guest", .{ .bind = "127.0.0.1" });
    defer guest.destroy();
    try host.startHosting();
    host.lock();
    _ = try host.host.?.store.share(.{ .id = "p1", .name = "Over RTC", .version = 1 }, null);
    host.unlock();
    const offer = try host.invite();
    defer testing.allocator.free(offer);
    host.lock();
    const host_pc = host.invites.items[0].hs.pc;
    host.unlock();
    var joined: pair.Joined = .{};
    try guest.join(offer, &joined);
    defer testing.allocator.free(joined.code);
    guest.lock();
    const guest_pc = guest.answer.?.hs.pc;
    guest.unlock();
    const pc = if (from == .host) host_pc else guest_pc;
    var accepted: pair.Accepted = .{};
    try host.accept(joined.code, &accepted);
    const d = Deadline.start(io, 20_000);
    while (guest.status().state != .joined) try d.tick();

    const spares = [2]c_int{ spare(pc, "not-the-pairing", 0), spare(pc, pair.config.channel_label, 1) };
    defer for (spares) |dc| {
        _ = pair.rtc.rtcDeleteDataChannel(dc);
    };
    while (!closed[0].load(.acquire) or !closed[1].load(.acquire)) d.tick() catch return error.SpareChannelKept;
    var client = try server.connect(testing.allocator, io, guest.status().address(), null);
    defer client.deinit();
    try testing.expectEqual(@as(i64, 1), try client.getProjectVersion("p1"));
    try testing.expectEqual(pair.pairing.State.joined, guest.status().state);
}

test "pair rtc: a channel the guest does not adopt is deleted, and the link stays" {
    try sparesDeleted(.host);
}

test "pair rtc: a channel a guest opens beside the link is deleted by the host, and the link stays" {
    try sparesDeleted(.guest);
}
