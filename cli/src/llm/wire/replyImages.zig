//! The pictures and clips a model reply carries (llm-providers.md §6.6): each wire's image and video
//! parts, checked against providers.json → `replyImages` into the canonical `{ mediaType, data }`;
//! the rest are dropped and counted, never an error. A URL is never fetched. Twin of
//! browser/js/llm/replyImages.js.
const std = @import("std");
const config = @import("../config.zig");
const providers = @import("../providers.zig");
const json = @import("json.zig");
const replySniff = @import("replySniff.zig");

const member = json.member;
const memberStr = json.memberStr;
const Value = std.json.Value;

/// One kept picture: its sniffed type (static) and its base64 with whitespace removed (owned).
pub const Image = struct { media_type: []const u8, data: []u8 };

/// A reply's kept pictures in reply order, at most `maxCount`, and how many were dropped.
pub const Pictures = struct {
    images: std.ArrayList(Image) = .empty,
    dropped: usize = 0,

    pub fn deinit(self: *Pictures, gpa: std.mem.Allocator) void {
        for (self.images.items) |img| gpa.free(img.data);
        self.images.deinit(gpa);
        self.* = .{};
    }
};

pub const isClipType = replySniff.isClipType;

/// Collect `root`'s pictures on `provider`'s wire into `out` (§6.6's where-column).
pub fn collect(gpa: std.mem.Allocator, provider: config.Provider, root: Value, out: *Pictures) error{OutOfMemory}!void {
    switch (provider) {
        .ollama => for (list(if (member(root, "message")) |m| member(m, "images") else null)) |d|
            try add(gpa, out, null, if (d == .string) d.string else null),
        .openai_compat => {
            const msg = firstMessage(root) orelse return;
            for (list(member(msg, "content"))) |p| {
                const t = memberStr(p, "type") orelse continue;
                if (std.mem.eql(u8, t, "image_url") or std.mem.eql(u8, t, "video_url")) try addUrl(gpa, out, partUrl(p, t));
            }
            for (list(member(msg, "images"))) |p| try addUrl(gpa, out, partUrl(p, memberStr(p, "type") orelse ""));
        },
        .stencil_server => for (list(member(root, "images"))) |i|
            try add(gpa, out, memberStr(i, "mediaType"), memberStr(i, "data")),
        .anthropic => for (list(member(root, "content"))) |b| {
            const t = memberStr(b, "type") orelse continue;
            if (!std.mem.eql(u8, t, "image")) continue;
            const s = member(b, "source") orelse Value.null;
            const base64 = std.mem.eql(u8, memberStr(s, "type") orelse "", "base64");
            try add(gpa, out, memberStr(s, "media_type"), if (base64) memberStr(s, "data") orelse "" else null);
        },
    }
}

/// `choices[0].message`, or null.
pub fn firstMessage(root: Value) ?Value {
    const ch = member(root, "choices") orelse return null;
    if (ch != .array or ch.array.items.len == 0) return null;
    return member(ch.array.items[0], "message");
}

fn list(v: ?Value) []const Value {
    const a = v orelse return &.{};
    return if (a == .array) a.array.items else &.{};
}

/// `image_url.url` / `video_url.url` (by the part's type), or a bare string one.
fn partUrl(p: Value, part_type: []const u8) ?[]const u8 {
    const key = if (std.mem.eql(u8, part_type, "video_url")) "video_url" else "image_url";
    const iu = member(p, key) orelse return null;
    return if (iu == .string) iu.string else memberStr(iu, "url");
}

/// A `data:<type>;base64,` URL candidate; any other URL is dropped, never fetched.
fn addUrl(gpa: std.mem.Allocator, out: *Pictures, url_in: ?[]const u8) !void {
    const url = std.mem.trim(u8, url_in orelse "", " \t\r\n");
    if (url.len < 5 or !std.ascii.eqlIgnoreCase(url[0..5], "data:")) return add(gpa, out, null, null);
    const rest = url[5..];
    const semi = std.mem.indexOfScalar(u8, rest, ';') orelse return add(gpa, out, null, null);
    const kind = rest[0..semi];
    const tail = rest[semi..];
    if (!isMediaType(kind) or tail.len < 8 or !std.ascii.eqlIgnoreCase(tail[0..8], ";base64,")) return add(gpa, out, null, null);
    return add(gpa, out, kind, tail[8..]);
}

fn isMediaType(kind: []const u8) bool {
    const slash = std.mem.indexOfScalar(u8, kind, '/') orelse return false;
    const major = kind[0..slash];
    const minor = kind[slash + 1 ..];
    if (major.len == 0 or minor.len == 0) return false;
    for (major) |c| if (!std.ascii.isAlphabetic(c)) return false;
    for (minor) |c| if (!std.ascii.isAlphanumeric(c) and std.mem.indexOfScalar(u8, ".+-", c) == null) return false;
    return true;
}

/// One candidate: kept while under `maxCount` and passing every check, else counted dropped; one
/// past the count is dropped before a byte of it is copied.
fn add(gpa: std.mem.Allocator, out: *Pictures, declared: ?[]const u8, data: ?[]const u8) error{OutOfMemory}!void {
    if (out.images.items.len >= providers.get().reply_images.maxCount) {
        out.dropped += 1;
        return;
    }
    const img = (try check(gpa, declared, data)) orelse {
        out.dropped += 1;
        return;
    };
    out.images.append(gpa, img) catch |e| {
        gpa.free(img.data);
        return e;
    };
}

fn check(gpa: std.mem.Allocator, declared: ?[]const u8, data: ?[]const u8) error{OutOfMemory}!?Image {
    const raw = data orelse return null;
    var n: usize = 0;
    for (raw) |c| n += @intFromBool(!std.ascii.isWhitespace(c));
    const b64 = try gpa.alloc(u8, n);
    var i: usize = 0;
    for (raw) |c| if (!std.ascii.isWhitespace(c)) {
        b64[i] = c;
        i += 1;
    };
    const sniffed = admit(b64, declared) orelse {
        gpa.free(b64);
        return null;
    };
    return .{ .media_type = sniffed, .data = b64 };
}

/// The sniffed type when `b64` is padded standard base64 within `maxClipBytes` (`maxBytes` for a
/// picture) whose bytes start with an allowed signature agreeing with `declared`; null otherwise.
fn admit(b64: []const u8, declared: ?[]const u8) ?[]const u8 {
    if (b64.len < 16 or b64.len % 4 != 0) return null;
    const body = std.mem.trimEnd(u8, b64, "=");
    const pad = b64.len - body.len;
    if (pad > 2) return null;
    for (body) |c| if (!std.ascii.isAlphanumeric(c) and c != '+' and c != '/') return null;
    const caps = providers.get().reply_images;
    const decoded = b64.len / 4 * 3 - pad;
    if (decoded > caps.maxClipBytes) return null;
    var head: [replySniff.head_len]u8 = undefined;
    const got = decodeInto(&head, body[0..@min(body.len, 16)]);
    const sniffed = replySniff.sniff(got) orelse return null;
    if (declared) |d| if (d.len != 0 and !std.ascii.eqlIgnoreCase(d, sniffed)) return null;
    if (!replySniff.isClipType(sniffed) and decoded > caps.maxBytes) return null;
    return sniffed;
}

/// Decode unpadded base64 `src` into `dst`, tolerating non-zero trailing bits as `atob` does;
/// the caller has checked the alphabet. Returns the bytes written.
pub fn decodeInto(dst: []u8, src: []const u8) []u8 {
    var acc: u32 = 0;
    var bits: u5 = 0;
    var n: usize = 0;
    for (src) |c| {
        if (c == '=') break;
        acc = (acc << 6) | sextet(c);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (n == dst.len) break;
            dst[n] = @truncate(acc >> bits);
            n += 1;
        }
    }
    return dst[0..n];
}

fn sextet(c: u8) u32 {
    return switch (c) {
        'A'...'Z' => c - 'A',
        'a'...'z' => c - 'a' + 26,
        '0'...'9' => c - '0' + 52,
        '+' => 62,
        else => 63,
    };
}

/// A kept picture's bytes (owned): its base64 decoded.
pub fn decodeAlloc(gpa: std.mem.Allocator, b64: []const u8) error{OutOfMemory}![]u8 {
    const body = std.mem.trimEnd(u8, b64, "=");
    const out = try gpa.alloc(u8, body.len * 6 / 8);
    _ = decodeInto(out, body);
    return out;
}

test "a candidate past maxCount is dropped before a byte of it is copied" {
    const a = std.testing.allocator;
    const png = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGNgYGD4DwABBAEAwS2OUAAAAABJRU5ErkJggg==";
    var out: Pictures = .{};
    defer out.deinit(a);
    for (0..providers.get().reply_images.maxCount) |_| try add(a, &out, "image/png", png);
    var none = std.testing.FailingAllocator.init(a, .{ .fail_index = 0 });
    try add(none.allocator(), &out, "image/png", png);
    try std.testing.expectEqual(@as(usize, 1), out.dropped);
    try std.testing.expectEqual(@as(usize, providers.get().reply_images.maxCount), out.images.items.len);
}
