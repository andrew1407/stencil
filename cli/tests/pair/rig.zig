// The test rig for a whole pairing inside one process: a host pairing and a guest pairing over a
// loopback link, and one project the host shares; and a message cut into frames by the endpoint's own
// `nextFrameOf`, for the suites that feed a receiver frame by frame.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const Link = @import("../../src/pair/link/link.zig").Link;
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
        self.host.lock();
        const a = self.host.newId();
        self.host.unlock();
        self.guest.lock();
        const b = self.guest.newId();
        self.guest.unlock();
        return .{
            .{ .id = a, .body = .{ .loopback = b }, .inbox = &self.guest.inbox },
            .{ .id = b, .body = .{ .loopback = a }, .inbox = &self.host.inbox },
        };
    }

    pub fn waitFor(self: *Rig, p: *pair.Pairing, state: pair.pairing.State) !void {
        const t0 = std.Io.Clock.now(.awake, self.io()).toMilliseconds();
        while (p.status().state != state) {
            if (std.Io.Clock.now(.awake, self.io()).toMilliseconds() - t0 > 5000) return error.Timeout;
            try self.io().sleep(.fromMilliseconds(10), .awake);
        }
    }

    pub fn stop(self: *Rig) void {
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
