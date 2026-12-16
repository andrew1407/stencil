//! A console guest's arrival (contracts/pair/pair-contract.md §5, §7): the welcome becomes a server
//! connection, tried again at a boundary past its back-off until a client holds the host's address, and a `/pair
//! host` typed meanwhile is refused without forgetting the join.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const boundary = @import("../../src/console/handlers/pair/boundary.zig");
const netWait = @import("../../src/console/netWait.zig");
const server = @import("../../src/server/client.zig");
const harness = @import("console_harness.zig");
const Capture = harness.Capture;
const testing = std.testing;

const pairRig = @import("../pair/rig.zig");

test "pair guest: a join whose connection fails is not joined, and a boundary past the back-off tries again" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const host = try pair.Pairing.create(a, io, "Host Mac", .{});
    defer host.destroy();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try host.startHosting();
    const guest = try pair.Pairing.create(a, io, "Guest Box", .{});
    session.pair.pairing = guest;
    try pairRig.linkUp(host, guest);
    defer pairRig.endHost(host);
    try pairRig.waitState(io, guest, .joined, 5000);

    // Out of the registry, no request finds a tunnel to the host's address: the connection fails.
    pair.pairing.registry[guest.slot].store(null, .release);
    pair.pairing.registry[host.slot].store(null, .release);
    const clocked = harness.fakeClock(io);
    _ = boundary.poll(&session, clocked);
    _ = boundary.poll(&session, clocked);
    try testing.expect(!session.pair.joined_seen);
    try testing.expectEqual(@as(usize, 0), session.servers.items.len);
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, cap.text(), "error: pairing: "));

    _ = try console.handle(&session, io, "/pair host");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "AlreadyPairing") != null);
    try testing.expectEqual(pair.pairing.State.joined, guest.status().state);

    pair.pairing.registry[guest.slot].store(guest, .release);
    pair.pairing.registry[host.slot].store(host, .release);
    // §5: a failed connection waits retry.firstMs before the next try, then doubles.
    _ = boundary.poll(&session, clocked);
    try testing.expect(!session.pair.joined_seen);
    harness.clock_ms += pair.config.retry_first_ms;
    _ = boundary.poll(&session, clocked);
    try testing.expect(session.pair.joined_seen);
    try testing.expectEqual(@as(usize, 1), session.servers.items.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "joined \"Host Mac\" as a viewer") != null);
}

const Presses = struct {
    left: usize,
    fn poll(ctx: *anyopaque, _: i32) bool {
        const self: *Presses = @ptrCast(@alignCast(ctx));
        if (self.left == 0) return true;
        self.left -= 1;
        return false;
    }
};

test "pair guest: a Ctrl-C ends the wait on a host that never answers the connection" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const host = try pair.Pairing.create(a, io, "Host Mac", .{});
    defer host.destroy();
    const guest = try pair.Pairing.create(a, io, "Guest Box", .{});
    defer guest.destroy();
    try host.startHosting();
    try pairRig.linkUp(host, guest);
    defer pairRig.endHost(host);
    try pairRig.waitState(io, guest, .joined, 5000);

    // Out of the registry and its pump held still, the host answers nothing; the guest's tunnel still takes the request.
    pair.pairing.registry[host.slot].store(null, .release);
    defer pair.pairing.registry[host.slot].store(host, .release);
    host.lock();
    var presses = Presses{ .left = 2 };
    const prev = netWait.install(.{ .ctx = &presses, .poll = Presses.poll });
    defer _ = netWait.install(prev);
    const st = guest.status();
    const got = server.connect(a, io, st.address(), null);
    host.unlock();
    host.leave(); // before the guest goes, so the held request is never answered into its inbox
    try testing.expectError(server.Error.Cancelled, got);
}
