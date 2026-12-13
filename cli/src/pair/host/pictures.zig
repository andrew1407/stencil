//! The host's shared-chat pictures (contracts/pair/pair-contract.md §6c "Pictures."): a guest's posted
//! `{type, data}` checked and decoded, and the store `GET /pair/chat/images/{id}` reads — random ids,
//! `caps.maxChatImageStore` bytes in all, the oldest going first. Browser twin: host/guests.js.
const std = @import("std");
const config = @import("../config.zig");
const header = @import("../../imageHeader/sniff.zig");
const Blob = @import("../wire/blob.zig").Blob;

pub const ImageType = config.ImageType;

/// A picture an entry shows or a guest sent: borrowed in an `Entry`, owned in a `Post`.
pub const Picture = struct { type: ImageType, bytes: []const u8 };

pub const id_len = 16;

/// What an entry names of a held picture, as the wire carries it.
pub const Ref = struct { id: [id_len]u8, type: ImageType };

/// `blob` is held by the store and by every response still sending the picture.
const Held = struct { ref: Ref, blob: *Blob, entry: u32 };

/// Whether `bytes` start with `t`'s signature: PNG, JPEG `FF D8 FF`, WebP `RIFF????WEBP`.
pub fn signed(t: ImageType, bytes: []const u8) bool {
    return switch (t) {
        .png => std.mem.startsWith(u8, bytes, "\x89PNG\r\n\x1a\n"),
        .jpeg => std.mem.startsWith(u8, bytes, "\xff\xd8\xff"),
        .webp => bytes.len >= 12 and std.mem.eql(u8, bytes[0..4], "RIFF") and std.mem.eql(u8, bytes[8..12], "WEBP"),
    };
}

/// §6c: whether the size `bytes`' header declares (PNG IHDR, a JPEG frame header, a WebP VP8, VP8L or
/// VP8X chunk) is within `caps.maxChatImageSide` and `caps.maxChatImagePixels`; a size that cannot be read is not.
pub fn sized(bytes: []const u8, caps: config.Caps) bool {
    const d = header.sniff(bytes) orelse return false;
    return d.width <= caps.maxChatImageSide and d.height <= caps.maxChatImageSide and @as(u64, d.width) * d.height <= caps.maxChatImagePixels;
}

/// Whether a picture of type `t` may ride the shared chat: its signature and its declared size.
pub fn admits(t: ImageType, bytes: []const u8, caps: config.Caps) bool {
    return signed(t, bytes) and sized(bytes, caps);
}

/// The chat type whose signature `bytes` carry, or null.
pub fn sniff(bytes: []const u8) ?ImageType {
    for ([_]ImageType{ .png, .jpeg, .webp }) |t| if (signed(t, bytes)) return t;
    return null;
}

pub fn freeAll(gpa: std.mem.Allocator, pics: []const Picture) void {
    for (pics) |p| gpa.free(p.bytes);
    gpa.free(pics);
}

/// A guest's `images` (§6c), owned: none when absent, else at most `caps.maxChatImages` `{type, data}`
/// of a known type and its signature, each sized to `caps.maxChatImageBytes` before any byte decodes.
pub fn decodePosted(gpa: std.mem.Allocator, v: ?std.json.Value, caps: config.Caps) error{ bad, OutOfMemory }![]Picture {
    const arr = (v orelse return &.{});
    if (arr != .array or arr.array.items.len > caps.maxChatImages) return error.bad;
    for (arr.array.items) |item| _ = try sizeOf(item, caps);
    const out = try gpa.alloc(Picture, arr.array.items.len);
    var filled: usize = 0;
    errdefer {
        for (out[0..filled]) |p| gpa.free(p.bytes);
        gpa.free(out);
    }
    for (arr.array.items, out) |item, *o| {
        o.* = try decodeOne(gpa, item, caps);
        filled += 1;
    }
    return out;
}

fn field(item: std.json.Value, key: []const u8) ?[]const u8 {
    if (item != .object) return null;
    const v = item.object.get(key) orelse return null;
    return if (v == .string) v.string else null;
}

fn sizeOf(item: std.json.Value, caps: config.Caps) error{bad}!usize {
    _ = config.imageTypeOf(field(item, "type") orelse return error.bad) orelse return error.bad;
    const n = std.base64.standard.Decoder.calcSizeForSlice(field(item, "data") orelse return error.bad) catch return error.bad;
    return if (n > caps.maxChatImageBytes) error.bad else n;
}

fn decodeOne(gpa: std.mem.Allocator, item: std.json.Value, caps: config.Caps) error{ bad, OutOfMemory }!Picture {
    const t = config.imageTypeOf(field(item, "type").?).?;
    const bytes = try gpa.alloc(u8, try sizeOf(item, caps));
    errdefer gpa.free(bytes);
    std.base64.standard.Decoder.decode(bytes, field(item, "data").?) catch return error.bad;
    if (!admits(t, bytes, caps)) return error.bad;
    return .{ .type = t, .bytes = bytes };
}

/// The pictures the host holds, each for one entry; its allocator is the chat's.
pub const Store = struct {
    held: std.ArrayList(Held) = .empty,
    total: usize = 0,

    pub fn deinit(self: *Store, gpa: std.mem.Allocator) void {
        self.clear(gpa);
        self.held.deinit(gpa);
    }

    pub fn clear(self: *Store, gpa: std.mem.Allocator) void {
        for (self.held.items) |h| h.blob.release(gpa);
        self.held.clearRetainingCapacity();
        self.total = 0;
    }

    /// Holds a copy of `p` for entry `entry` under a new random id, the oldest going while the
    /// store would pass `cap`; null when `p` alone passes it.
    pub fn add(self: *Store, gpa: std.mem.Allocator, io: std.Io, cap: usize, entry: u32, p: Picture) !?Ref {
        if (p.bytes.len > cap) return null;
        try self.held.ensureUnusedCapacity(gpa, 1);
        const bytes = try gpa.dupe(u8, p.bytes);
        errdefer gpa.free(bytes);
        const blob = try Blob.create(gpa, bytes);
        while (self.total + p.bytes.len > cap) self.dropAt(gpa, 0);
        var ref = Ref{ .id = undefined, .type = p.type };
        while (true) {
            randomId(io, &ref.id);
            if (self.get(&ref.id) == null) break;
        }
        self.held.appendAssumeCapacity(.{ .ref = ref, .blob = blob, .entry = entry });
        self.total += p.bytes.len;
        return ref;
    }

    pub fn get(self: *const Store, id: []const u8) ?Picture {
        for (self.held.items) |h| if (std.mem.eql(u8, &h.ref.id, id)) return .{ .type = h.ref.type, .bytes = h.blob.bytes };
        return null;
    }

    /// The picture under `id` for a response to send without copying it: its blob, retained.
    pub fn share(self: *const Store, id: []const u8) ?struct { type: ImageType, blob: *Blob } {
        for (self.held.items) |h| if (std.mem.eql(u8, &h.ref.id, id)) return .{ .type = h.ref.type, .blob = h.blob.retain() };
        return null;
    }

    /// The pictures of entry `entry` go with it.
    pub fn dropEntry(self: *Store, gpa: std.mem.Allocator, entry: u32) void {
        var i: usize = 0;
        while (i < self.held.items.len) {
            if (self.held.items[i].entry == entry) self.dropAt(gpa, i) else i += 1;
        }
    }

    fn dropAt(self: *Store, gpa: std.mem.Allocator, i: usize) void {
        const h = self.held.orderedRemove(i);
        self.total -= h.blob.bytes.len;
        h.blob.release(gpa);
    }
};

fn randomId(io: std.Io, out: *[id_len]u8) void {
    const chars = "abcdefghijklmnopqrstuvwxyz0123456789";
    var raw: [id_len]u8 = undefined;
    io.random(&raw);
    for (raw, out) |b, *c| c.* = chars[b % chars.len];
}

const png1 = "\x89PNG\r\n\x1a\nrest";

test "a held picture has an id the pattern takes, and the oldest go past the store's cap" {
    const a = std.testing.allocator;
    var s: Store = .{};
    defer s.deinit(a);
    const first = (try s.add(a, std.testing.io, 20, 1, .{ .type = .png, .bytes = png1 })).?;
    try std.testing.expect(config.isChatImageId(&first.id));
    const second = (try s.add(a, std.testing.io, 20, 2, .{ .type = .png, .bytes = png1 })).?;
    try std.testing.expect(s.get(&first.id) == null and s.get(&second.id) != null);
    try std.testing.expectEqual(@as(usize, png1.len), s.total);
    try std.testing.expect(try s.add(a, std.testing.io, 4, 3, .{ .type = .png, .bytes = png1 }) == null);
    s.dropEntry(a, 2);
    try std.testing.expectEqual(@as(usize, 0), s.total);
    try std.testing.expect(s.get(&second.id) == null);
}

test "a shared picture outlives its eviction until the response sending it lets go" {
    const a = std.testing.allocator;
    var s: Store = .{};
    defer s.deinit(a);
    const ref = (try s.add(a, std.testing.io, 20, 1, .{ .type = .png, .bytes = png1 })).?;
    const sending = s.share(&ref.id).?;
    s.dropEntry(a, 1);
    try std.testing.expect(s.get(&ref.id) == null);
    try std.testing.expectEqualStrings(png1, sending.blob.bytes);
    sending.blob.release(a);
}

test "a posted picture is a known type, decodes, fits the caps and carries its signature and a size within them" {
    const a = std.testing.allocator;
    const cases = [_]struct { []const u8, bool }{
        .{ "[{\"type\":\"image/jpeg\",\"data\":\"/9j/wAARCAAMABA=\"}]", true },
        .{ "[{\"type\":\"image/webp\",\"data\":\"UklGRhYAAABXRUJQVlA4WAoAAAAAAAAAAwAAAgAA\"}]", true },
        .{ "[{\"type\":\"image/png\",\"data\":\"iVBORw0KGgoAAAANSUhEUgAAABAAAAAM\"}]", true },
        .{ "[{\"type\":\"image/jpeg\",\"data\":\"/9j/4A==\"}]", false },
        .{ "[{\"type\":\"image/png\",\"data\":\"iVBORw0KGgpyZXN0\"}]", false },
        .{ "[{\"type\":\"image/webp\",\"data\":\"UklGRhYAAABXRUJQVlA4WAoAAAAAAAAAACAAAAAA\"}]", false },
        .{ "[{\"type\":\"image/webp\",\"data\":\"UklGRhYAAABXRUJQVlA4WAoAAAAAAAAA/x8A/x8A\"}]", false },
        .{ "[{\"type\":\"image/webp\",\"data\":\"UklGRgAAAABXRUJR\"}]", false },
        .{ "[{\"type\":\"image/gif\",\"data\":\"R0lGODlh\"}]", false },
        .{ "[{\"type\":\"image/jpeg\",\"data\":\"/9j/4A\"}]", false },
        .{ "[{\"type\":\"image/jpeg\",\"data\":\"/9j/4AAAAAAAAAAAAAAA\"}]", false },
        .{ "[{\"type\":\"image/jpeg\"}]", false },
        .{ "{\"type\":\"image/jpeg\"}", false },
    };
    for (cases) |c| {
        var p = try std.json.parseFromSlice(std.json.Value, a, c[0], .{});
        defer p.deinit();
        const got = decodePosted(a, p.value, .{ .maxChatImageBytes = 30 });
        if (c[1]) freeAll(a, try got) else try std.testing.expectError(error.bad, got);
    }
    try std.testing.expectEqual(@as(usize, 0), (try decodePosted(a, null, .{})).len);
    try std.testing.expectEqual(ImageType.webp, sniff("RIFF\x00\x00\x00\x00WEBPVP8 ").?);
    try std.testing.expect(sniff("BM\x00\x00") == null);
}

test "a picture of caps.maxChatImagePixels exactly is taken, one pixel row more is not" {
    const at = std.base64.standard.Decoder;
    var buf: [30]u8 = undefined;
    try at.decode(&buf, "UklGRhYAAABXRUJQVlA4WAoAAAAAAAAA/x8A/xcA");
    try std.testing.expect(admits(.webp, &buf, .{}));
    try std.testing.expect(!admits(.webp, &buf, .{ .maxChatImagePixels = 8192 * 6144 - 1 }));
    try std.testing.expect(!admits(.png, &buf, .{}));
}
