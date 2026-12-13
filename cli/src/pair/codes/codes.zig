//! The copy/paste signalling codes (contracts/pair/pair-contract.md §8): a u32 length and the
//! zlib-deflated JSON payload, base64url, behind a prefix — Qt's qCompress layout. Browser twin:
//! browser/js/net/pair/rtc/codes.js; desktop rtc/PairCodes.cpp; corpus fixtures/pair/codes.json.
const std = @import("std");
const config = @import("../config.zig");
const zlib = @import("zlib.zig");
const verify = @import("verify.zig");
const depth = @import("../wire/depth.zig");

const b64 = std.base64.url_safe_no_pad;

pub const Kind = enum { offer, answer };

/// Why a code did not decode; the corpus names each reason.
pub const Reason = error{ tooLong, prefix, base64, truncated, tooLarge, inflate, length, json, sdp, secret };
pub const reasons = [_][]const u8{ "tooLong", "prefix", "base64", "truncated", "tooLarge", "inflate", "length", "json", "sdp", "secret" };

/// A decoded payload; `secret` is "" for an answer. Owned.
pub const Payload = struct {
    sdp: []u8,
    secret: []u8,
    name: []u8,

    pub fn deinit(self: *Payload, gpa: std.mem.Allocator) void {
        gpa.free(self.sdp);
        std.crypto.secureZero(u8, self.secret);
        gpa.free(self.secret);
        gpa.free(self.name);
        self.* = undefined;
    }
};

pub fn prefixOf(kind: Kind) []const u8 {
    return if (kind == .offer) config.offer_prefix else config.answer_prefix;
}

pub const SecretBuf = [b64.Encoder.calcSize(config.secret_bytes)]u8;

/// A fresh random secret of `code.secretBytes` bytes, base64url.
pub fn newSecret(io: std.Io, out: *SecretBuf) []const u8 {
    var raw: [config.secret_bytes]u8 = undefined;
    io.random(&raw);
    return b64.Encoder.encode(out, &raw);
}

fn validSecret(s: []const u8) bool {
    const n = b64.Decoder.calcSizeForSlice(s) catch return false;
    if (n != config.secret_bytes) return false;
    var raw: [config.secret_bytes]u8 = undefined;
    b64.Decoder.decode(&raw, s) catch return false;
    return true;
}

/// The code for a payload, after the checks a decode makes; owned.
pub fn encode(gpa: std.mem.Allocator, kind: Kind, sdp: []const u8, secret: []const u8, name: []const u8) ![]u8 {
    if (!std.mem.startsWith(u8, sdp, "v=0") or verify.fingerprintsRefused(sdp)) return error.sdp;
    if (kind == .offer and !validSecret(secret)) return error.secret;
    var nb: config.NameBuf = undefined;
    const clean = config.cleanName(&nb, name, (config.Caps{}).maxNameChars);
    const json = if (kind == .offer)
        try std.json.Stringify.valueAlloc(gpa, .{ .sdp = sdp, .secret = secret, .name = clean }, .{})
    else
        try std.json.Stringify.valueAlloc(gpa, .{ .sdp = sdp, .name = clean }, .{});
    defer wipe(gpa, json);
    const z = try zlib.deflate(gpa, json);
    defer wipe(gpa, z);
    const raw = try gpa.alloc(u8, 4 + z.len);
    defer wipe(gpa, raw);
    std.mem.writeInt(u32, raw[0..4], @intCast(json.len), .big);
    @memcpy(raw[4..], z);
    const prefix = prefixOf(kind);
    const out = try gpa.alloc(u8, prefix.len + b64.Encoder.calcSize(raw.len));
    @memcpy(out[0..prefix.len], prefix);
    _ = b64.Encoder.encode(out[prefix.len..], raw);
    return out;
}

/// An offer's bytes carry its secret: wiped before they go back.
fn wipe(gpa: std.mem.Allocator, bytes: []u8) void {
    std.crypto.secureZero(u8, bytes);
    gpa.free(bytes);
}

/// A pasted code's payload, every check of §8 made; only the fields the kind names survive.
pub fn decode(gpa: std.mem.Allocator, kind: Kind, text: []const u8) (Reason || error{OutOfMemory})!Payload {
    var compact: std.ArrayList(u8) = .empty;
    defer compact.deinit(gpa);
    // §8: space, tab, CR and LF alone; any other white space is a character of the code.
    for (text) |c| if (std.mem.indexOfScalar(u8, " \t\r\n", c) == null) {
        if (compact.items.len == config.max_code_chars) return error.tooLong;
        try compact.append(gpa, c);
    };
    const s = compact.items;
    if (!std.mem.startsWith(u8, s, prefixOf(kind))) return error.prefix;
    const enc = s[prefixOf(kind).len..];
    const n = b64.Decoder.calcSizeForSlice(enc) catch return error.base64;
    const raw = try gpa.alloc(u8, n);
    defer gpa.free(raw);
    b64.Decoder.decode(raw, enc) catch return error.base64;
    if (raw.len < 5) return error.truncated;
    const declared = std.mem.readInt(u32, raw[0..4], .big);
    if (declared > config.max_code_json_bytes) return error.tooLarge;
    const json = zlib.inflateCapped(gpa, raw[4..], config.max_code_json_bytes) catch |e| return switch (e) {
        error.TooLarge => error.tooLarge,
        error.Inflate => error.inflate,
        error.OutOfMemory => error.OutOfMemory,
    };
    defer wipe(gpa, json);
    if (json.len != declared) return error.length;
    depth.mendSurrogates(json);
    return normalize(gpa, kind, json);
}

fn normalize(gpa: std.mem.Allocator, kind: Kind, json: []const u8) (Reason || error{OutOfMemory})!Payload {
    if (!depth.within(json, .{})) return error.json;
    var p = std.json.parseFromSlice(std.json.Value, gpa, json, .{}) catch |e| return if (e == error.OutOfMemory) error.OutOfMemory else error.json;
    defer p.deinit();
    if (p.value != .object) return error.json;
    const o = p.value.object;
    const sdp_v = o.get("sdp") orelse return error.sdp;
    if (sdp_v != .string or !std.mem.startsWith(u8, sdp_v.string, "v=0") or verify.fingerprintsRefused(sdp_v.string)) return error.sdp;
    var secret: []const u8 = "";
    if (kind == .offer) {
        const v = o.get("secret") orelse return error.secret;
        if (v != .string or !validSecret(v.string)) return error.secret;
        secret = v.string;
    }
    var nb: config.NameBuf = undefined;
    const name_v = o.get("name");
    const name = if (name_v != null and name_v.? == .string) config.cleanName(&nb, name_v.?.string, (config.Caps{}).maxNameChars) else "";
    const sdp = try namedCandidates(gpa, sdp_v.string);
    errdefer gpa.free(sdp);
    const sec = try gpa.dupe(u8, secret);
    errdefer gpa.free(sec);
    return .{ .sdp = sdp, .secret = sec, .name = try gpa.dupe(u8, name) };
}

/// §8: the SDP without the `a=candidate` lines whose connection address is neither an IP literal nor
/// an mDNS `.local` name, so no peer's code has a host name resolved; owned.
pub fn namedCandidates(gpa: std.mem.Allocator, sdp: []const u8) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    var lines = std.mem.splitScalar(u8, sdp, '\n');
    var first = true;
    while (lines.next()) |line| {
        const bare = if (std.mem.endsWith(u8, line, "\r")) line[0 .. line.len - 1] else line;
        if (std.mem.startsWith(u8, line, "a=candidate:") and !literalCandidate(bare)) continue;
        if (!first) try out.append(gpa, '\n');
        try out.appendSlice(gpa, line);
        first = false;
    }
    return out.toOwnedSlice(gpa);
}

/// `a=candidate:<foundation> <component> <transport> <priority> <address> …`: whether the address is
/// an IPv4 or IPv6 literal or an mDNS name (`<label>.….local`, letters, digits and `-`).
fn literalCandidate(line: []const u8) bool {
    var fields = std.mem.splitScalar(u8, line["a=candidate:".len..], ' ');
    for (0..4) |_| _ = fields.next() orelse return false;
    const addr = fields.next() orelse return false;
    if (addr.len > ".local".len and std.ascii.endsWithIgnoreCase(addr, ".local")) {
        var labels = std.mem.splitScalar(u8, addr[0 .. addr.len - ".local".len], '.');
        while (labels.next()) |l| {
            if (l.len == 0) return false;
            for (l) |c| if (!std.ascii.isAlphanumeric(c) and c != '-') return false;
        }
        return true;
    }
    if (std.mem.indexOfScalar(u8, addr, '%') != null) return false;
    _ = std.Io.net.IpAddress.parse(addr, 0) catch return false;
    return true;
}

test "a code's candidates keep IP literals and mDNS names, and drop any other host name" {
    const a = std.testing.allocator;
    const sdp = "v=0\r\na=candidate:1 1 UDP 1 192.168.1.5 5000 typ host\r\na=candidate:2 1 UDP 1 evil.example.com 5000 typ host\r\n" ++
        "a=candidate:3 1 UDP 1 ab12-cd.local 5000 typ host\r\na=candidate:4 1 UDP 1 fe80::1 5000 typ host\r\na=candidate:5 1 UDP\r\nm=x";
    const got = try namedCandidates(a, sdp);
    defer a.free(got);
    try std.testing.expectEqualStrings("v=0\r\na=candidate:1 1 UDP 1 192.168.1.5 5000 typ host\r\na=candidate:3 1 UDP 1 ab12-cd.local 5000 typ host\r\n" ++
        "a=candidate:4 1 UDP 1 fe80::1 5000 typ host\r\nm=x", got);
}

test "a code round-trips and names its kind" {
    const a = std.testing.allocator;
    const code = try encode(a, .answer, "v=0\r\ns=-\r\n", "", "Ann\x01");
    defer a.free(code);
    try std.testing.expect(std.mem.startsWith(u8, code, prefixOf(.answer)));
    var p = try decode(a, .answer, code);
    defer p.deinit(a);
    try std.testing.expectEqualStrings("Ann", p.name);
    try std.testing.expectError(error.prefix, decode(a, .offer, code));
    // Only ASCII space, tab, CR and LF are stripped: a vertical tab, a form feed or U+00A0 spoils the code.
    const spaced = try std.mem.concat(a, u8, &.{ " \t", code[0..30], "\r\n ", code[30..], "\n" });
    defer a.free(spaced);
    var again = try decode(a, .answer, spaced);
    again.deinit(a);
    for ([_][]const u8{ "\x0b", "\x0c", "\u{a0}" }) |odd| {
        const bad = try std.mem.concat(a, u8, &.{ code[0..30], odd, code[30..] });
        defer a.free(bad);
        try std.testing.expectError(error.base64, decode(a, .answer, bad));
    }
    try std.testing.expectError(error.sdp, encode(a, .answer, "v=0\r\na=fingerprint:sha-256 AB\r\na=fingerprint:sha-256 AC\r\n", "", ""));
}

test "a paste past maxCodeChars is tooLong before the rest of it is copied" {
    var counting = std.testing.FailingAllocator.init(std.testing.allocator, .{});
    const paste = try std.testing.allocator.alloc(u8, 64 * config.max_code_chars);
    defer std.testing.allocator.free(paste);
    @memset(paste, 'A');
    try std.testing.expectError(error.tooLong, decode(counting.allocator(), .offer, paste));
    try std.testing.expect(counting.allocated_bytes < 8 * config.max_code_chars);
}
