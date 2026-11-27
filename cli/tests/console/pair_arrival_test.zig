//! A console guest's arrival (contracts/pair/pair-contract.md §5, §7): the welcome becomes a server
//! connection, tried again at each boundary until a client holds the host's address, and a `/pair
//! host` typed meanwhile is refused without forgetting the join.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const boundary = @import("../../src/console/handlers/pair/boundary.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

fn joined(io: std.Io, p: *pair.Pairing) !void {
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (p.status().state != .joined) {
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 5000) return error.Timeout;
        try io.sleep(.fromMilliseconds(10), .awake);
    }
}

test "pair guest: a join whose connection fails is not joined, and the next boundary tries again" {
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
    host.lock();
    const hid = host.newId();
    host.unlock();
    guest.lock();
    const gid = guest.newId();
    guest.unlock();
    try host.admitLink(.{ .id = hid, .body = .{ .loopback = gid }, .inbox = &guest.inbox }, "s3cret");
    try guest.joinLink(.{ .id = gid, .body = .{ .loopback = hid }, .inbox = &host.inbox }, "s3cret");
    try joined(io, guest);

    // Out of the registry, no request finds a tunnel to the host's address: the connection fails.
    pair.pairing.registry[guest.slot].store(null, .release);
    pair.pairing.registry[host.slot].store(null, .release);
    _ = boundary.poll(&session, io);
    _ = boundary.poll(&session, io);
    try testing.expect(!session.pair.joined_seen);
    try testing.expectEqual(@as(usize, 0), session.servers.items.len);
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, cap.text(), "error: pairing: "));

    _ = try console.handle(&session, io, "/pair host");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "AlreadyPairing") != null);
    try testing.expectEqual(pair.pairing.State.joined, guest.status().state);

    pair.pairing.registry[guest.slot].store(guest, .release);
    pair.pairing.registry[host.slot].store(host, .release);
    _ = boundary.poll(&session, io);
    try testing.expect(session.pair.joined_seen);
    try testing.expectEqual(@as(usize, 1), session.servers.items.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "joined \"Host Mac\" as a viewer") != null);
}
