// The one channel a link is (contracts/pair/pair-contract.md §2), over real WebRTC on 127.0.0.1: a
// channel the host opens under another label, and a second under the pairing's own, are deleted by
// the guest — the host hears each close — and the pairing goes on over the first. Skips without -Dpair.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const testing = std.testing;

var closed = [2]std.atomic.Value(bool){ .init(false), .init(false) };

fn onClosed(_: c_int, ptr: ?*anyopaque) callconv(.c) void {
    closed[@intFromPtr(ptr) - 1].store(true, .release);
}

/// A channel on the host's end of the connection that carries its newest link, watched for its close.
fn spare(pc: c_int, label: [*:0]const u8, slot: usize) c_int {
    const dc = pair.rtc.rtcCreateDataChannel(pc, label);
    pair.rtc.rtcSetUserPointer(dc, @ptrFromInt(slot + 1));
    _ = pair.rtc.rtcSetClosedCallback(dc, onClosed);
    return dc;
}

test "pair rtc: a channel the guest does not adopt is deleted, and the link stays" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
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
    const pc = host.invites.items[0].hs.pc;
    host.unlock();
    var joined: pair.Joined = .{};
    try guest.join(offer, &joined);
    defer testing.allocator.free(joined.code);
    var accepted: pair.Accepted = .{};
    try host.accept(joined.code, &accepted);
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (guest.status().state != .joined) {
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 20_000) return error.Timeout;
        try io.sleep(.fromMilliseconds(20), .awake);
    }

    const spares = [2]c_int{ spare(pc, "not-the-pairing", 0), spare(pc, pair.config.channel_label, 1) };
    defer for (spares) |dc| {
        _ = pair.rtc.rtcDeleteDataChannel(dc);
    };
    while (!closed[0].load(.acquire) or !closed[1].load(.acquire)) {
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 20_000) return error.SpareChannelKept;
        try io.sleep(.fromMilliseconds(20), .awake);
    }
    var client = try server.connect(testing.allocator, io, guest.status().address(), null);
    defer client.deinit();
    try testing.expectEqual(@as(i64, 1), try client.getProjectVersion("p1"));
    try testing.expectEqual(pair.pairing.State.joined, guest.status().state);
}
