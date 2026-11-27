//! A stored file's bytes, held by the host's store and by every response still sending them, so a
//! GET queues the stored bytes rather than a copy (contracts/pair §6); the last holder frees them.
//! Browser twin: a Uint8Array the store and the response share; desktop: an implicitly shared QByteArray.
const std = @import("std");

pub const Blob = struct {
    refs: std.atomic.Value(usize) = .init(1),
    bytes: []u8,

    /// One holder of `bytes`, taken only when this succeeds.
    pub fn create(gpa: std.mem.Allocator, bytes: []u8) !*Blob {
        const b = try gpa.create(Blob);
        b.* = .{ .bytes = bytes };
        return b;
    }

    pub fn retain(self: *Blob) *Blob {
        _ = self.refs.fetchAdd(1, .monotonic);
        return self;
    }

    pub fn release(self: *Blob, gpa: std.mem.Allocator) void {
        if (self.refs.fetchSub(1, .acq_rel) != 1) return;
        gpa.free(self.bytes);
        gpa.destroy(self);
    }
};

test "the bytes live until the last holder lets go" {
    const a = std.testing.allocator;
    const b = try Blob.create(a, try a.dupe(u8, "pixels"));
    const sending = b.retain();
    b.release(a);
    try std.testing.expectEqualStrings("pixels", sending.bytes);
    sending.release(a);
}
