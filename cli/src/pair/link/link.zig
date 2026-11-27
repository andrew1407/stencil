//! The link every pairing body implements (contracts/pair/pair-contract.md §2): a reliable, ordered,
//! message-preserving pipe that sends, reports its queued bytes and closes. A loopback end hands
//! its bytes to its peer through the inbox; a WebRTC end to its data channel. Twin: link.js.
const std = @import("std");
const config = @import("../config.zig");
const rtc = @import("rtc.zig");
const inboxMod = @import("../run/inbox.zig");

pub const Body = union(enum) {
    /// The other end's link id.
    loopback: u32,
    rtc: struct { pc: i32, dc: i32 },
};

pub const Link = struct {
    id: u32,
    body: Body,
    inbox: *inboxMod.Inbox,
    closed: bool = false,
    close_code: config.Close = .linkLost,
    /// Bytes a loopback's reader has yet to take: 0 in a pairing, set by a test to stall the link.
    backlog: usize = 0,

    pub fn maxChunk(self: *const Link) usize {
        return switch (self.body) {
            .loopback => config.chunk_loopback,
            .rtc => config.chunk_rtc,
        };
    }

    /// Queued bytes not yet on the wire; a loopback's are already its peer's.
    pub fn bufferedAmount(self: *const Link) usize {
        return switch (self.body) {
            .loopback => self.backlog,
            .rtc => |r| rtc.buffered(r.dc),
        };
    }

    /// False when the link is gone or refused the message.
    pub fn send(self: *Link, bytes: []const u8) bool {
        if (self.closed or bytes.len > self.maxChunk()) return false;
        return switch (self.body) {
            .loopback => |peer| blk: {
                self.inbox.pushMessage(peer, bytes, true);
                break :blk true;
            },
            .rtc => |r| rtc.send(r.dc, bytes),
        };
    }

    /// `send`, then `bytes` wiped when they carry an invite's secret (a hello's, §5).
    pub fn sendWiped(self: *Link, bytes: []u8, wipe: bool) bool {
        defer if (wipe) std.crypto.secureZero(u8, bytes);
        return self.send(bytes);
    }

    /// The link's one end: its peer hears `code` (a loopback) or loses the channel (WebRTC).
    pub fn close(self: *Link, code: config.Close) void {
        if (self.closed) return;
        self.closed = true;
        self.close_code = code;
        switch (self.body) {
            .loopback => |peer| self.inbox.push(.{ .id = peer, .kind = .closed, .code = code }),
            .rtc => |*r| {
                rtc.destroy(r.pc, r.dc);
                r.* = .{ .pc = -1, .dc = -1 };
            },
        }
    }

    /// The far end went away: nothing more is sent, and the body is let go.
    pub fn ended(self: *Link, code: config.Close) void {
        if (self.closed) return;
        self.closed = true;
        self.close_code = code;
        if (self.body == .rtc) {
            rtc.destroy(self.body.rtc.pc, self.body.rtc.dc);
            self.body = .{ .rtc = .{ .pc = -1, .dc = -1 } };
        }
    }
};

test "a frame sent wiped is zeroed whether or not the link took it" {
    var link = Link{ .id = 1, .body = .{ .loopback = 2 }, .inbox = undefined, .closed = true };
    var bytes = "secret".*;
    try std.testing.expect(!link.sendWiped(&bytes, true));
    try std.testing.expectEqualSlices(u8, &@as([6]u8, @splat(0)), &bytes);
}
