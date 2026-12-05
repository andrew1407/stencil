//! A tunnelled request as the responder reads it and the answer it gives (contracts/pair §3, §6):
//! the head's fields, the link-scoped tokens, the path's segments decoded once and the query's
//! pairs. Browser twin: the helpers of browser/js/net/pair/host/responder.js.
const std = @import("std");
const config = @import("../config.zig");
const Message = @import("../wire/message.zig").Message;
const Blob = @import("../wire/blob.zig").Blob;

pub const Request = struct {
    method: []const u8,
    path: []const u8,
    query: []const u8 = "",
    authorization: []const u8 = "",
    if_none_match: []const u8 = "",
    body: []const u8 = "",
    /// The message `body` lies in, when a route may take it rather than copy it; null for a borrowed body.
    message: ?*Message = null,

    /// The body, owned by `gpa` (the message's own allocator when it has one): taken whole, never copied twice.
    pub fn takeBody(self: *const Request, gpa: std.mem.Allocator) ![]u8 {
        return if (self.message) |m| m.takeBody(gpa) else gpa.dupe(u8, self.body);
    }
};

pub const Response = struct {
    status: u16,
    content_type: []const u8 = "",
    etag_buf: [24]u8 = undefined,
    etag_len: usize = 0,
    nosniff: bool = false,
    /// Owned by the responder's allocator, or `blob`'s bytes when it is set (a stored file, never copied).
    body: []u8 = &.{},
    blob: ?*Blob = null,

    pub fn deinit(self: *const Response, gpa: std.mem.Allocator) void {
        if (self.blob) |b| b.release(gpa) else gpa.free(self.body);
    }

    pub fn etag(self: *const Response) []const u8 {
        return self.etag_buf[0..self.etag_len];
    }

    pub fn setEtag(self: *Response, version: i64) void {
        self.etag_len = (std.fmt.bufPrint(&self.etag_buf, "\"v{d}\"", .{version}) catch unreachable).len;
    }

    /// The stream body's front (§3): the u32 head length, then the head `{status, headers}`; owned.
    pub fn front(self: *const Response, gpa: std.mem.Allocator) ![]u8 {
        var out: std.Io.Writer.Allocating = .init(gpa);
        errdefer out.deinit();
        out.writer.writeAll(&.{ 0, 0, 0, 0 }) catch return error.OutOfMemory;
        var js: std.json.Stringify = .{ .writer = &out.writer };
        js.beginObject() catch return error.OutOfMemory;
        js.objectField("status") catch return error.OutOfMemory;
        js.write(self.status) catch return error.OutOfMemory;
        js.objectField("headers") catch return error.OutOfMemory;
        js.beginObject() catch return error.OutOfMemory;
        const fields = [_]struct { []const u8, []const u8 }{
            .{ "content-type", self.content_type },
            .{ "etag", self.etag() },
            .{ "x-content-type-options", if (self.nosniff) "nosniff" else "" },
        };
        for (fields) |f| if (f[1].len != 0) {
            js.objectField(f[0]) catch return error.OutOfMemory;
            js.write(f[1]) catch return error.OutOfMemory;
        };
        js.endObject() catch return error.OutOfMemory;
        js.endObject() catch return error.OutOfMemory;
        const bytes = try out.toOwnedSlice();
        std.mem.writeInt(u32, bytes[0..4], @intCast(bytes.len - 4), .big);
        return bytes;
    }
};

const token_len = config.token_prefix.len + 2 * config.token_random_bytes;
const max_tokens = config.token_max_per_link;

/// The newest `token.maxPerLink` tokens one link minted; a newer mint retires the oldest.
pub const Tokens = struct {
    held: [max_tokens][token_len]u8 = undefined,
    n: usize = 0,
    next: usize = 0,

    pub fn mint(self: *Tokens, io: std.Io) []const u8 {
        var raw: [config.token_random_bytes]u8 = undefined;
        io.random(&raw);
        const slot = &self.held[self.next];
        slot[0..config.token_prefix.len].* = config.token_prefix.*;
        slot[config.token_prefix.len..].* = std.fmt.bytesToHex(raw, .lower);
        self.next = (self.next + 1) % max_tokens;
        self.n = @min(self.n + 1, max_tokens);
        return slot;
    }

    /// Whether `t` is one of them, compared in constant time as the secret is.
    pub fn has(self: *const Tokens, t: []const u8) bool {
        if (t.len != token_len) return false;
        var hit = false;
        for (self.held[0..self.n]) |*h| hit = std.crypto.timing_safe.eql([token_len]u8, h.*, t[0..token_len].*) or hit;
        return hit;
    }
};

pub const max_segments = 8;
/// The most bytes a path's segments decode to together: every id a route reaches fits it.
pub const max_path_bytes = 1024;

/// The path's segments, each percent-decoded once into `buf`; null when one decodes to a '/' or a
/// dot segment, is not UTF-8, or there are too many.
pub fn segments(buf: []u8, path: []const u8, out: *[max_segments][]const u8) ?[][]const u8 {
    if (path.len == 0 or path[0] != '/') return null;
    var n: usize = 0;
    var at: usize = 0;
    var it = std.mem.splitScalar(u8, path[1..], '/');
    while (it.next()) |raw| {
        if (n == max_segments) return null;
        const seg = percentDecode(buf[at..], raw, false) orelse return null;
        if (std.mem.indexOfScalar(u8, seg, '/') != null or std.mem.eql(u8, seg, "..") or std.mem.eql(u8, seg, ".")) return null;
        if (!std.unicode.utf8ValidateSlice(seg)) return null;
        out[n] = seg;
        n += 1;
        at += seg.len;
    }
    return out[0..n];
}

/// Whether a `%` in `path` is not followed by two hex digits, as net/http refuses a request line.
pub fn malformedEscape(path: []const u8) bool {
    for (path, 0..) |c, i| {
        if (c == '%' and (i + 3 > path.len or !std.ascii.isHex(path[i + 1]) or !std.ascii.isHex(path[i + 2]))) return true;
    }
    return false;
}

/// `%XX` decoded; a query (`form`) also reads `+` as a space and keeps a malformed escape.
fn percentDecode(out: []u8, s: []const u8, form: bool) ?[]const u8 {
    var n: usize = 0;
    var i: usize = 0;
    while (i < s.len) : (n += 1) {
        if (n == out.len) return null;
        if (s[i] == '%') {
            // `%` and two hex digits, as decodeURIComponent reads it: `%+F` and `%-1` are no escape.
            const escape = i + 3 <= s.len and std.ascii.isHex(s[i + 1]) and std.ascii.isHex(s[i + 2]);
            if (!escape) {
                if (!form) return null;
                out[n] = '%';
                i += 1;
                continue;
            }
            out[n] = std.fmt.parseInt(u8, s[i + 1 .. i + 3], 16) catch unreachable;
            i += 3;
        } else {
            out[n] = if (form and s[i] == '+') ' ' else s[i];
            i += 1;
        }
    }
    return out[0..n];
}

/// The first value the query names for `key` (URLSearchParams `get`), decoded into `buf`: null
/// when the query names none, `TooLong` when the value does not fit `buf`.
pub fn queryGet(buf: []u8, query: []const u8, key: []const u8) error{TooLong}!?[]const u8 {
    var it = std.mem.splitScalar(u8, query, '&');
    while (it.next()) |pair| {
        if (pair.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, pair, '=') orelse pair.len;
        var kb: [64]u8 = undefined;
        const k = percentDecode(&kb, pair[0..eq], true) orelse continue;
        if (!std.mem.eql(u8, k, key)) continue;
        return percentDecode(buf, if (eq < pair.len) pair[eq + 1 ..] else "", true) orelse error.TooLong;
    }
    return null;
}

test "a link keeps its newest tokens, a newer mint retiring the oldest" {
    var threaded = std.Io.Threaded.init(std.testing.allocator, .{});
    defer threaded.deinit();
    var tokens: Tokens = .{};
    var first: [token_len]u8 = undefined;
    @memcpy(&first, tokens.mint(threaded.io()));
    for (1..config.token_max_per_link) |_| _ = tokens.mint(threaded.io());
    try std.testing.expect(tokens.has(&first));
    const newest = tokens.mint(threaded.io());
    try std.testing.expect(!tokens.has(&first));
    try std.testing.expect(tokens.has(newest));
}

test "segments decode once and refuse a decoded slash or dot" {
    var buf: [256]u8 = undefined;
    var out: [max_segments][]const u8 = undefined;
    const s = segments(&buf, "/projects/a%20b", &out).?;
    try std.testing.expectEqualStrings("a b", s[1]);
    try std.testing.expect(segments(&buf, "/projects/..%2Fp1", &out) == null);
    try std.testing.expect(segments(&buf, "/projects/%zz", &out) == null);
    for ([_][]const u8{ "/projects/%+F", "/projects/%-1", "/projects/%G0", "/projects/p%", "/projects/p%4" }) |bad| try std.testing.expect(segments(&buf, bad, &out) == null);
    for ([_][]const u8{ "/projects/%+F", "/projects/%-1", "/projects/%G0", "/projects/p%", "/projects/p%4" }) |bad| try std.testing.expect(malformedEscape(bad));
    try std.testing.expect(!malformedEscape("/projects/p%31") and !malformedEscape("/projects/..%2Fp1"));
    var qb: [64]u8 = undefined;
    try std.testing.expectEqualStrings("png", (try queryGet(&qb, "w=1&ext=png&ext=jpg", "ext")).?);
    try std.testing.expect(try queryGet(&qb, "w=1", "h") == null);
    try std.testing.expectError(error.TooLong, queryGet(qb[0..4], "w=12345", "w"));
    try std.testing.expectEqualStrings("a% Fb", (try queryGet(&qb, "k=a%+Fb", "k")).?);
}
