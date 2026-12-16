//! A console guest at the prompt boundary (contracts/pair/pair-contract.md §6a, §7): it follows
//! the host's focus into the host's project over a loopback link, and once the pairing ends that
//! picture clears while a picture of its own, kept from the first focus, stays unlinked.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const image = @import("../../src/media/image.zig");
const boundary = @import("../../src/console/handlers/pair/boundary.zig");
const pairRig = @import("../pair/rig.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

/// A host pairing sharing one 4x3 picture and leading to it, a guest session joined to it.
pub const Rig = struct {
    host: *pair.Pairing,
    session: console.Session,

    pub fn start(self: *Rig, io: std.Io) !void {
        const a = testing.allocator;
        try self.host.startHosting();
        try self.share();
        const guest = try pair.Pairing.create(a, io, "Guest Box", .{});
        self.session.pair.pairing = guest;
        try pairRig.linkUp(self.host, guest);
    }

    /// Shares `p1` and leads to it.
    fn share(self: *Rig) !void {
        self.host.lock();
        defer self.host.unlock();
        const store = &self.host.host.?.store;
        _ = try store.share(.{ .id = "p1", .name = "Shared", .hasImage = true, .imageW = 4, .imageH = 3, .version = 1 }, "{\"lines\":[]}");
        var px: [4 * 3 * 4]u8 = @splat(200);
        try store.setFile(store.get("p1").?, "original", try image.encode(testing.allocator, .{ .width = 4, .height = 3, .pixels = &px }, .png), "png");
        try self.host.host.?.setFocus(true, "p1", "Shared");
    }

    /// Runs the prompt boundary until `done` holds, five seconds at most.
    pub fn until(self: *Rig, io: std.Io, done: *const fn (*console.Session) bool) !void {
        const d = pairRig.Deadline.start(io, 5000);
        while (true) {
            _ = boundary.poll(&self.session, io);
            if (done(&self.session)) return;
            try d.tick();
        }
    }
};

pub fn followed(s: *console.Session) bool {
    return s.hasRemote() and s.hasImage();
}

fn asked(s: *console.Session) bool {
    return s.pair.asked;
}

fn over(s: *console.Session) bool {
    return s.pair.pairing.?.status().state == .idle;
}

fn decline(_: ?*anyopaque, _: []const u8) bool {
    return false;
}

test "pair guest: a followed host project clears when the pairing ends" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, followed);
    try testing.expect(pair.isPairAddress(r.session.remote_url.?));
    try testing.expectEqualStrings("p1", r.session.remote_id.?);
    // Followed by id, named as the host names it: the line and the header never show the id.
    try testing.expect(std.mem.indexOf(u8, cap.text(), "fetched \"Shared\" from") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"p1\"") == null);

    cap.buf.clearRetainingCapacity();
    r.host.leave();
    try r.until(io, over);
    try testing.expect(!r.session.hasImage());
    try testing.expect(!r.session.hasRemote() and !r.session.sync);
    try testing.expectEqual(@as(usize, 0), r.session.servers.items.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "pairing ended (the other side left) — the host's picture was cleared") != null);
}

test "pair guest: a picture of its own, kept from the first focus, stays once the pairing ends" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a, .confirm_fn = decline } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&r.session, io, "/blank 40 30 white");
    try r.start(io);
    try r.until(io, asked);
    try testing.expect(!r.session.hasRemote());

    cap.buf.clearRetainingCapacity();
    r.host.leave();
    try r.until(io, over);
    try testing.expect(r.session.hasImage());
    try testing.expectEqualStrings("blank", r.session.label.?);
    try testing.expectEqual(@as(usize, 0), r.session.servers.items.len);
    try testing.expectEqualStrings("pairing ended (the other side left) — what you hold stays a plain local picture\n", cap.text());
}

fn joinedSeen(s: *console.Session) bool {
    return s.pair.joined_seen;
}

pub fn madeEditor(s: *console.Session) bool {
    return s.pair.access_seen == .edit;
}

test "pair guest: its join names its access, and the host's change to it is said once" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, joinedSeen);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "joined \"Host Mac\" as a viewer — its projects are read-only here") != null);

    cap.buf.clearRetainingCapacity();
    try testing.expect(r.host.guestAccess(pairRig.code, .edit) != null);
    try r.until(io, madeEditor);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"Host Mac\" made you an editor\n") != null);
    cap.buf.clearRetainingCapacity();
    _ = boundary.poll(&r.session, io);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "made you") == null);
}

fn removedHere(s: *console.Session) bool {
    return s.pair.pairing.?.status().state == .idle and !s.pair.joined_seen;
}

test "pair guest: a guest the host removes is told why, and '/pair remove' ends that guest alone" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, joinedSeen);
    cap.buf.clearRetainingCapacity();
    try testing.expect(r.host.removeGuest("87654321") == null);
    try testing.expect(r.host.removeGuest(pairRig.code) != null);
    try r.until(io, over);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "pairing ended (the host removed you)") != null);

    // The same host as a console: its '/pair remove' names the guest by its verification code, once, and
    // a code no guest has, or a row number, is refused.
    var host = console.Session{ .gpa = a };
    defer host.deinit();
    const guest = try pair.Pairing.create(a, io, "Guest Box", .{});
    defer guest.destroy();
    _ = try console.handle(&host, io, "/blank 40 30 white");
    _ = try console.handle(&host, io, "/pair host");
    const hp = host.pair.pairing.?;
    try pairRig.linkUp(hp, guest);
    defer pairRig.endHost(hp);
    const arrived = pairRig.Deadline.start(io, 5000);
    while (hp.status().guests().len != 1) {
        _ = boundary.poll(&host, io);
        try arrived.tick();
    }
    _ = boundary.poll(&host, io);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&host, io, "/pair access 12345678 edit");
    try testing.expectEqualStrings("\"Guest Box\" (verification 12345678) is now an editor\n", cap.text());
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&host, io, "/pair remove 87654321");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "no one guest has verification 87654321") != null);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&host, io, "/pair remove 1");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "usage: /pair") != null);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&host, io, "/pair remove 12345678");
    try testing.expectEqualStrings("removed \"Guest Box\" — 0 paired now\n", cap.text());
    const removed = pairRig.Deadline.start(io, 5000);
    while (guest.status().state != .ended) {
        _ = boundary.poll(&host, io);
        try removed.tick();
    }
    try testing.expectEqual(pair.config.Close.removed, guest.status().end_code);
    for (0..10) |_| _ = boundary.poll(&host, io);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "a guest left") == null);
    try testing.expectEqual(.hosting, hp.status().state);
}
