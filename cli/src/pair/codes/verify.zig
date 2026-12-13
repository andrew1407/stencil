//! The verification code both sides show (contracts/pair/pair-contract.md §8): SHA-256 over the two
//! sorted DTLS fingerprints, as `verify.digits` digits. Browser twin: rtc/verify.js; desktop:
//! rtc/PairCodes.cpp; corpus common/fixtures/pair/codes.json (`fingerprints`, `verify`).
const std = @import("std");
const config = @import("../config.zig");

/// Room for one normalized fingerprint line.
pub const FingerprintBuf = [256]u8;

const Named = union(enum) { none, one: []const u8, refused };

/// One `a=fingerprint:<alg> <hex>` line as `<alg lower-case> <HEX UPPER-CASE>` in `buf`; null for any
/// other line, `Malformed` for a fingerprint line past reading or too long for `buf`.
fn normalized(buf: *FingerprintBuf, raw: []const u8) error{Malformed}!?[]const u8 {
    const line = if (std.mem.endsWith(u8, raw, "\r")) raw[0 .. raw.len - 1] else raw;
    const tag = "a=fingerprint:";
    if (!std.mem.startsWith(u8, line, tag)) return null;
    const rest = line[tag.len..];
    const sp = std.mem.indexOfAny(u8, rest, &std.ascii.whitespace) orelse return error.Malformed;
    const alg = rest[0..sp];
    var end = sp + 1;
    while (end < rest.len and (std.ascii.isHex(rest[end]) or rest[end] == ':')) end += 1;
    const hex = rest[sp + 1 .. end];
    if (alg.len == 0 or rest[sp] != ' ' or hex.len == 0) return error.Malformed;
    for (rest[end..]) |c| if (!std.ascii.isWhitespace(c)) return error.Malformed;
    if (alg.len + 1 + hex.len > buf.len) return error.Malformed;
    _ = std.ascii.lowerString(buf[0..alg.len], alg);
    buf[alg.len] = ' ';
    _ = std.ascii.upperString(buf[alg.len + 1 ..][0..hex.len], hex);
    return buf[0 .. alg.len + 1 + hex.len];
}

/// What the SDP's fingerprint lines name: DTLS may check any of them, so two that differ, or one past
/// reading, name none and refuse the SDP (§8).
fn named(buf: *FingerprintBuf, sdp: []const u8) Named {
    var first: ?[]const u8 = null;
    var other: FingerprintBuf = undefined;
    var lines = std.mem.splitScalar(u8, sdp, '\n');
    while (lines.next()) |raw| {
        const f = (normalized(if (first == null) buf else &other, raw) catch return .refused) orelse continue;
        if (first) |one| {
            if (!std.mem.eql(u8, one, f)) return .refused;
        } else first = f;
    }
    return if (first) |one| .{ .one = one } else .none;
}

/// The SDP's fingerprint, normalized; null when it names none, two that differ or one past reading.
pub fn sdpFingerprint(buf: *FingerprintBuf, sdp: []const u8) ?[]const u8 {
    return switch (named(buf, sdp)) {
        .one => |f| f,
        else => null,
    };
}

/// Whether the SDP names fingerprints that are not all the same, or one past reading: a code carrying it is refused.
pub fn fingerprintsRefused(sdp: []const u8) bool {
    var buf: FingerprintBuf = undefined;
    return named(&buf, sdp) == .refused;
}

/// The code for two fingerprints, in either order.
pub fn verificationCode(out: *[config.verify_digits]u8, a: []const u8, b: []const u8) []const u8 {
    const lo, const hi = if (std.mem.order(u8, a, b) == .gt) .{ b, a } else .{ a, b };
    var h = std.crypto.hash.sha2.Sha256.init(.{});
    h.update(lo);
    h.update("\n");
    h.update(hi);
    var d: [32]u8 = undefined;
    h.final(&d);
    const n = std.mem.readInt(u32, d[0..4], .big) % std.math.pow(u32, 10, config.verify_digits);
    _ = std.fmt.bufPrint(out, "{d:0>[1]}", .{ n, config.verify_digits }) catch unreachable;
    return out;
}

/// The code for a local and a remote SDP, or "" when either names no fingerprint.
pub fn ofSdp(out: *[config.verify_digits]u8, local: []const u8, remote: []const u8) []const u8 {
    var fa: FingerprintBuf = undefined;
    var fb: FingerprintBuf = undefined;
    const a = sdpFingerprint(&fa, local) orelse return "";
    const b = sdpFingerprint(&fb, remote) orelse return "";
    return verificationCode(out, a, b);
}

test "the verification code is eight digits, either order" {
    var x: [config.verify_digits]u8 = undefined;
    var y: [config.verify_digits]u8 = undefined;
    try std.testing.expectEqualStrings(verificationCode(&x, "sha-256 00", "sha-256 01"), verificationCode(&y, "sha-256 01", "sha-256 00"));
}

test "an SDP naming two fingerprints that differ names none; the same one twice is one" {
    var buf: FingerprintBuf = undefined;
    const twice = "v=0\r\na=fingerprint:sha-256 AB:CD\r\nm=x\r\na=fingerprint:SHA-256 ab:cd\r\n";
    try std.testing.expectEqualStrings("sha-256 AB:CD", sdpFingerprint(&buf, twice).?);
    try std.testing.expect(!fingerprintsRefused(twice));
    const two = "v=0\r\na=fingerprint:sha-256 AB:CD\r\na=fingerprint:sha-256 AB:CE\r\n";
    try std.testing.expect(sdpFingerprint(&buf, two) == null);
    try std.testing.expect(fingerprintsRefused(two));
    try std.testing.expect(!fingerprintsRefused("v=0\r\n"));
    try std.testing.expect(fingerprintsRefused("v=0\r\na=fingerprint:sha-256 AB:GG\r\n"));
    try std.testing.expect(fingerprintsRefused("v=0\r\na=fingerprint:sha-256 AB\r\na=fingerprint:sha-256\r\n"));
}
