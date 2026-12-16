// The test rig for a whole pairing inside one process: a host pairing and a guest pairing over a
// loopback link or real WebRTC, and one project the host shares; a bare host and a guest's hello; a
// poll's deadline; and a message cut
// into frames by the endpoint's own `nextFrameOf`, for the suites that feed a receiver frame by frame.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const Link = @import("../../src/pair/link/link.zig").Link;
const hostMod = @import("../../src/pair/host/host.zig");
const inboxMod = @import("../../src/pair/link/inbox.zig");
const testing = std.testing;

/// One frame, owned.
pub fn encode(a: std.mem.Allocator, f: frame.Frame) ![]u8 {
    return frame.encodeInto(try a.alloc(u8, config.header_bytes + f.payload.len), f);
}

/// Every frame of one message at `max_chunk`, as an endpoint sends them; free with `freeFrames`.
pub fn chunkMessage(a: std.mem.Allocator, t: config.FrameType, stream: u32, bytes: []const u8, max_chunk: usize) ![][]u8 {
    if (max_chunk <= config.header_bytes) return error.badFrame;
    var frames: std.ArrayList([]u8) = .empty;
    errdefer for (frames.items) |f| a.free(f);
    defer frames.deinit(a);
    const buf = try a.alloc(u8, max_chunk);
    defer a.free(buf);
    var at: usize = 0;
    while (true) {
        const f = frame.nextFrameOf(buf, t, stream, bytes, "", &at, max_chunk);
        try frames.ensureUnusedCapacity(a, 1);
        frames.appendAssumeCapacity(try a.dupe(u8, f));
        if (at == bytes.len) break;
    }
    return frames.toOwnedSlice(a);
}

pub fn freeFrames(a: std.mem.Allocator, frames: []const []u8) void {
    for (frames) |f| a.free(f);
    a.free(frames);
}

/// A guest's hello, as its JSON payload.
pub fn helloJson(comptime name: []const u8, comptime client_id: []const u8, comptime secret: []const u8) []const u8 {
    return "{\"v\":1,\"name\":\"" ++ name ++ "\",\"clientId\":\"" ++ client_id ++ "\",\"secret\":\"" ++ secret ++ "\"}";
}

/// `json` arriving on `g`'s link as its hello frame.
pub fn sayHello(g: *hostMod.Guest, json: []const u8) void {
    var buf: [256]u8 = undefined;
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = json }), 1);
}

/// A bare host named "Host" and the inbox its loopback links deliver to; start it in place.
pub const HostRig = struct {
    threaded: std.Io.Threaded,
    inbox: inboxMod.Inbox,
    h: *hostMod.Host,

    pub fn start(self: *HostRig) !void {
        self.threaded = .init(testing.allocator, .{});
        errdefer self.threaded.deinit();
        self.inbox = .{ .gpa = testing.allocator, .io = self.threaded.io() };
        self.h = try hostMod.Host.create(testing.allocator, self.threaded.io(), "Host");
    }

    /// A link `id` (its peer `id + 1`) behind `secret`, or the host's own when `own`.
    /// A guest on link `id`, shown and addressed by the verification code `codeOf(id)` (§8).
    pub fn guest(self: *HostRig, id: u32, secret: []const u8, own: bool) !*hostMod.Guest {
        const g = (try self.h.addLink(.{ .id = id, .body = .{ .loopback = id + 1 }, .inbox = &self.inbox }, secret, own, 0)).?;
        g.verification = codeOf(id);
        g.has_verification = true;
        return g;
    }

    pub fn stop(self: *HostRig) void {
        self.h.destroy();
        self.inbox.deinit();
        self.threaded.deinit();
    }
};

/// A poll's upper bound: `tick` sleeps one step, and is `error.Timeout` once `limit_ms` have passed.
pub const Deadline = struct {
    io: std.Io,
    t0: i64,
    limit_ms: i64,

    pub fn start(io: std.Io, limit_ms: i64) Deadline {
        return .{ .io = io, .t0 = std.Io.Clock.now(.awake, io).toMilliseconds(), .limit_ms = limit_ms };
    }

    pub fn elapsed(self: Deadline) i64 {
        return std.Io.Clock.now(.awake, self.io).toMilliseconds() - self.t0;
    }

    pub fn tick(self: Deadline) !void {
        if (self.elapsed() > self.limit_ms) return error.Timeout;
        try self.io.sleep(.fromMilliseconds(10), .awake);
    }
};

/// Waits until `p` is in `state`, `limit_ms` at most.
pub fn waitState(io: std.Io, p: *pair.Pairing, state: pair.pairing.State, limit_ms: i64) !void {
    const d = Deadline.start(io, limit_ms);
    while (p.status().state != state) try d.tick();
}

/// The two ends of a loopback link between `host` and `guest`: the host's, then the guest's.
pub fn loopback(host: *pair.Pairing, guest: *pair.Pairing) [2]Link {
    host.lock();
    const a = host.newId();
    host.unlock();
    guest.lock();
    const b = guest.newId();
    guest.unlock();
    return .{
        .{ .id = a, .body = .{ .loopback = b }, .inbox = &guest.inbox },
        .{ .id = b, .body = .{ .loopback = a }, .inbox = &host.inbox },
    };
}

/// The verification code a loopback guest is admitted with, as an invite's guest is shown (§8).
pub const code = "12345678";

/// A host rig's guest on link `id`: its verification code, the id zero-padded.
pub fn codeOf(id: u32) [pair.config.verify_digits]u8 {
    var out: [pair.config.verify_digits]u8 = undefined;
    _ = std.fmt.bufPrint(&out, "{d:0>8}", .{id}) catch unreachable;
    return out;
}

/// Ends `host`'s session while its guests still live: a host's bye goes straight into each guest's inbox,
/// so it runs before any guest pairing of a `linkUp` is destroyed.
pub fn endHost(host: *pair.Pairing) void {
    host.lock();
    defer host.unlock();
    host.teardown(.leaving);
}

/// Links `guest` to the hosting `host` over a loopback link behind one secret, as a taken invite does.
pub fn linkUp(host: *pair.Pairing, guest: *pair.Pairing) !void {
    const l = loopback(host, guest);
    try host.admitLink(l[0], "s3cret", code);
    try guest.joinLink(l[1], "s3cret");
}

/// A host and a guest paired over real WebRTC, the host sharing `p1` and the guest joined.
pub const Paired = struct {
    host: *pair.Pairing,
    guest: *pair.Pairing,
    offer: []u8,
    code: []u8,

    pub fn stop(self: Paired) void {
        self.guest.destroy();
        self.host.destroy();
        testing.allocator.free(self.code);
        testing.allocator.free(self.offer);
    }
};

/// The whole hand-over with `opts` on both sides: invite, join, accept, and the guest joined.
pub fn pairOverRtc(io: std.Io, opts: pair.Options) !Paired {
    const host = try pair.Pairing.create(testing.allocator, io, "Host", opts);
    errdefer host.destroy();
    const guest = try pair.Pairing.create(testing.allocator, io, "Guest", opts);
    errdefer guest.destroy();
    try host.startHosting();
    host.lock();
    _ = host.host.?.store.share(.{ .id = "p1", .name = "Over RTC", .version = 1 }, null) catch |e| {
        host.unlock();
        return e;
    };
    host.unlock();
    const offer = try host.invite();
    errdefer testing.allocator.free(offer);
    var joined: pair.Joined = .{};
    try guest.join(offer, &joined);
    errdefer testing.allocator.free(joined.code);
    var accepted: pair.Accepted = .{};
    try host.accept(joined.code, &accepted);
    try waitState(io, guest, .joined, 20_000);
    return .{ .host = host, .guest = guest, .offer = offer, .code = joined.code };
}

pub const Rig = struct {
    threaded: std.Io.Threaded,
    host: *pair.Pairing = undefined,
    guest: *pair.Pairing = undefined,

    pub fn io(self: *Rig) std.Io {
        return self.threaded.io();
    }

    pub fn start(self: *Rig) !void {
        self.host = try pair.Pairing.create(testing.allocator, self.io(), "Host Mac", .{});
        errdefer self.host.destroy();
        self.guest = try pair.Pairing.create(testing.allocator, self.io(), "Guest\x07 Box", .{});
        try self.host.startHosting();
    }

    /// The two ends of a loopback link between the host and the guest pairing.
    pub fn links(self: *Rig) [2]Link {
        return loopback(self.host, self.guest);
    }

    pub fn waitFor(self: *Rig, p: *pair.Pairing, state: pair.pairing.State) !void {
        return waitState(self.io(), p, state, 5000);
    }

    pub fn stop(self: *Rig) void {
        endHost(self.host);
        self.guest.destroy();
        self.host.destroy();
        self.threaded.deinit();
    }
};

pub fn shareOne(r: *Rig) ![]const u8 {
    r.host.lock();
    defer r.host.unlock();
    const store = &r.host.host.?.store;
    _ = try store.share(.{ .id = "p1", .name = "Shared", .hasImage = true, .imageW = 4, .imageH = 3, .version = 2 }, "{\"lines\":[]}");
    try store.setFile(store.get("p1").?, "original", try testing.allocator.dupe(u8, "\x01\x02\x03"), "png");
    return "p1";
}
