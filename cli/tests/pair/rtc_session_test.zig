// A real WebRTC pairing inside one process (contracts/pair/pair-contract.md §2, §8): a host's invite
// code, a guest's answer code, both verification codes equal, libdatachannel's data channel over
// 127.0.0.1, the guest's server client reading the host's project through it; a second answer refused
// and the channel dying mid-pairing. Skips without -Dpair. Spare channels: rtc_channels_test.zig.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const inboxMod = @import("../../src/pair/link/inbox.zig");
const rig = @import("rig.zig");
const testing = std.testing;

test "pair rtc: invite and answer codes open a data channel the guest's server client runs over" {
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
    try testing.expect(std.mem.startsWith(u8, offer, pair.config.offer_prefix));
    try testing.expectError(error.InviteOpen, host.invite()); // an answer names no invite: one waits at a time
    var joined: pair.Joined = .{};
    try guest.join(offer, &joined);
    defer testing.allocator.free(joined.code);
    try testing.expectEqualStrings("Host", joined.hostName());
    var accepted: pair.Accepted = .{};
    try testing.expectError(error.prefix, host.accept(offer, &accepted));
    try host.accept(joined.code, &accepted);
    try testing.expectEqualStrings("Guest", accepted.peer());
    try testing.expectEqual(@as(usize, pair.config.verify_digits), joined.verification_len);
    try testing.expectEqualStrings(joined.verification[0..joined.verification_len], accepted.verification[0..accepted.verification_len]);

    try rig.waitState(io, guest, .joined, 20_000);
    const st = guest.status();
    try testing.expectEqualStrings(accepted.verification[0..pair.config.verify_digits], &host.status().guests()[0].verification);
    var client = try server.connect(testing.allocator, io, st.address(), null);
    defer client.deinit();
    try testing.expectEqual(@as(i64, 1), try client.getProjectVersion("p1"));
    guest.leave();
    const gone = rig.Deadline.start(io, 10_000);
    while (host.status().guests().len != 0) try gone.tick();
}

test "pair rtc: a second answer to a spent invite is refused and leaves the first guest paired" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const p = try rig.pairOverRtc(io, .{ .bind = "127.0.0.1" });
    defer p.stop();
    var again: pair.Accepted = .{};
    try testing.expectError(error.NoInvite, p.host.accept(p.code, &again));
    try io.sleep(.fromMilliseconds(300), .awake); // an absence wait: a slow machine can only miss a late drop
    try testing.expectEqual(@as(usize, 1), p.host.status().guests().len);
    try testing.expectEqual(pair.pairing.State.joined, p.guest.status().state);
}

test "pair rtc: the data channel dying ends the guest with linkLost, its requests fail at once, and the host hosts on" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const p = try rig.pairOverRtc(io, .{ .bind = "127.0.0.1" });
    defer p.stop();
    var client = try server.connect(testing.allocator, io, p.guest.status().address(), null);
    defer client.deinit();
    p.guest.lock();
    p.guest.tunnel.?.ep.link.close(.linkLost); // the channel goes, no bye
    p.guest.unlock();
    try rig.waitState(io, p.guest, .ended, 20_000);
    try testing.expectEqual(pair.config.Close.linkLost, p.guest.status().end_code);
    const gone = rig.Deadline.start(io, 20_000);
    if (client.getProjectVersion("p1")) |_| return error.ReachedAGoneHost else |_| {} // any failure, but at once
    try testing.expect(gone.elapsed() < @divTrunc((pair.config.Timing{}).requestTimeoutMs, 2));
    while (p.host.status().guests().len != 0) try gone.tick();
    try testing.expectEqual(pair.pairing.State.hosting, p.host.status().state);
}

test "pair rtc: every connection and channel a pairing made is deleted once both sides are gone" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const before = pair.rtc.live.load(.monotonic);
    {
        const p = try rig.pairOverRtc(io, .{ .bind = "127.0.0.1" });
        defer p.stop();
        try testing.expect(pair.rtc.live.load(.monotonic) >= before + 4);
    }
    try testing.expectEqual(before, pair.rtc.live.load(.monotonic));
}

test "pair rtc: a link the host refuses (tooManyGuests) gives back its connection and channel at once" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const before = pair.rtc.live.load(.monotonic);
    const host = try pair.Pairing.create(testing.allocator, io, "Host", .{ .bind = "127.0.0.1" });
    defer host.destroy();
    const guest = try pair.Pairing.create(testing.allocator, io, "Guest", .{ .bind = "127.0.0.1" });
    try host.startHosting();
    const offer = try host.invite();
    defer testing.allocator.free(offer);
    var joined: pair.Joined = .{};
    guest.join(offer, &joined) catch |e| {
        guest.destroy();
        return e;
    };
    defer testing.allocator.free(joined.code);
    host.lock();
    host.host.?.store.caps.maxGuests = 0; // only the host's own guest fits: the next link is refused
    host.unlock();
    var accepted: pair.Accepted = .{};
    host.accept(joined.code, &accepted) catch |e| {
        guest.destroy();
        return e;
    };
    rig.waitState(io, guest, .ended, 20_000) catch |e| {
        guest.destroy();
        return e;
    };
    guest.destroy();
    const given_back = rig.Deadline.start(io, 10_000);
    while (pair.rtc.live.load(.monotonic) != before) given_back.tick() catch return error.RefusedLinkKept;
    try testing.expectEqual(@as(usize, 0), host.status().guests().len);
}

test "pair rtc: an invite is NoRoom while open invites, guests and links yet to say hello fill caps.maxGuests" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var peer = inboxMod.Inbox{ .gpa = testing.allocator, .io = io };
    defer peer.deinit();
    const host = try pair.Pairing.create(testing.allocator, io, "Host", .{ .bind = "127.0.0.1" });
    defer host.destroy();
    try host.startHosting();
    host.lock();
    host.host.?.store.caps.maxGuests = 0;
    host.unlock();
    try testing.expectError(error.NoRoom, host.invite());
    host.lock();
    host.host.?.store.caps.maxGuests = 1;
    const silent = try host.host.?.addLink(.{ .id = host.newId(), .body = .{ .loopback = 9 }, .inbox = &peer }, "s", false, host.now());
    host.unlock();
    try testing.expect(silent != null);
    try testing.expectError(error.NoRoom, host.invite());
}
