//! Direct pairing's numbers and words (contracts/pair/pair-contract.md): read from
//! common/config/pair.json at compile time (table.zig); its lists, pinned by tests/config/pair_drift_test.zig.
//! Browser twin: browser/js/net/pair/frames.js; desktop twin: desktop/src/net/pair/PairConfig.hpp.
const std = @import("std");
const t = @import("table.zig");

pub const protocol_version: i64 = t.int(null, "protocolVersion");
pub const header_bytes: usize = t.int("frame", "headerBytes");
pub const fin_flag: u8 = t.int("flags", "fin");

/// `frame.types`, by their wire ids.
pub const FrameType = enum(u8) { hello = 1, welcome = 2, bye = 3, request = 4, response = 5, event = 6, cancel = 7, ping = 8, pong = 9 };

/// `access.levels` (§6b): what a guest may do; `access.default` is `view`.
pub const Access = enum { edit, view };
pub const access_default: Access = .view;

/// `closeCodes`: why a link ended. A peer's unknown word reads as `leaving`.
pub const Close = enum { leaving, refused, removed, badSecret, beforeHello, badFrame, badFlags, unknownType, unexpectedType, lengthMismatch, frameTooLarge, jsonTooLarge, headTooLarge, bodyTooLarge, badHead, badJson, badStream, tooManyStreams, tooManyGuests, versionMismatch, idle, linkLost };

pub fn closeOf(word: []const u8) Close {
    return std.meta.stringToEnum(Close, word) orelse .leaving;
}

/// `caps.*`; a test overrides one field at a time, as the corpora's `caps` objects do.
pub const Caps = struct {
    maxFrameBytes: usize = t.int("caps", "maxFrameBytes"),
    maxJsonBytes: usize = t.int("caps", "maxJsonBytes"),
    maxJsonDepth: usize = t.int("caps", "maxJsonDepth"),
    maxJsonValues: usize = t.int("caps", "maxJsonValues"),
    maxHeadBytes: usize = t.int("caps", "maxHeadBytes"),
    maxBodyBytes: usize = t.int("caps", "maxBodyBytes"),
    maxStreams: usize = t.int("caps", "maxStreams"),
    maxGuests: usize = t.int("caps", "maxGuests"),
    maxNameChars: usize = t.int("caps", "maxNameChars"),
    maxIdChars: usize = t.int("caps", "maxIdChars"),
    maxProjectNameChars: usize = t.int("caps", "maxProjectNameChars"),
    maxRecordSide: usize = t.int("caps", "maxRecordSide"),
    maxGuestProjects: usize = t.int("caps", "maxGuestProjects"),
    maxGuestBytes: usize = t.int("caps", "maxGuestBytes"),
    maxRecordBytes: usize = t.int("caps", "maxRecordBytes"),
    maxChatEntries: usize = t.int("caps", "maxChatEntries"),
    maxChatChars: usize = t.int("caps", "maxChatChars"),
    maxChatPending: usize = t.int("caps", "maxChatPending"),
    maxChatPendingPerGuest: usize = t.int("caps", "maxChatPendingPerGuest"),
    maxChatImages: usize = t.int("caps", "maxChatImages"),
    maxChatImageBytes: usize = t.int("caps", "maxChatImageBytes"),
    maxChatImageSide: usize = t.int("caps", "maxChatImageSide"),
    maxChatImagePixels: usize = t.int("caps", "maxChatImagePixels"),
    maxChatImageStore: usize = t.int("caps", "maxChatImageStore"),
};

/// `timing.*`, in ms.
pub const Timing = struct {
    pingIntervalMs: i64 = t.int("timing", "pingIntervalMs"),
    idleTimeoutMs: i64 = t.int("timing", "idleTimeoutMs"),
    helloTimeoutMs: i64 = t.int("timing", "helloTimeoutMs"),
    requestTimeoutMs: i64 = t.int("timing", "requestTimeoutMs"),
    gatherTimeoutMs: i64 = t.int("timing", "gatherTimeoutMs"),
    inviteTtlMs: i64 = t.int("timing", "inviteTtlMs"),
};

/// `retry.*` (§5): a guest that tries its first handshake again waits `firstMs`, doubling to `maxMs`.
pub const retry_first_ms: i64 = t.int("retry", "firstMs");
pub const retry_max_ms: i64 = t.int("retry", "maxMs");

pub const chunk_loopback: usize = t.int("chunk", "loopback");
pub const chunk_rtc: usize = t.int("chunk", "rtc");
pub const channel_label = t.str("rtc", "channelLabel");
pub const buffered_low_bytes: usize = t.int("rtc", "bufferedLowBytes");
pub const buffered_high_bytes: usize = t.int("rtc", "bufferedHighBytes");

pub const address_scheme = t.str("address", "scheme");
pub const address_suffix = t.str("address", "suffix");
/// `address.linkIdPattern` is `^[a-z0-9]{8,32}$`.
pub const link_id_min: usize = 8;
pub const link_id_max: usize = 32;

pub const token_prefix = t.str("token", "prefix");
pub const token_random_bytes: usize = t.int("token", "randomBytes");
/// `token.maxPerLink`: a link keeps its newest tokens, a newer mint retiring the oldest.
pub const token_max_per_link: usize = t.int("token", "maxPerLink");

/// `chat.guestOps` (§6c): the only assistant ops a guest's message may run.
pub const chat_guest_ops = [_][]const u8{ "crop", "rotate", "tilt", "filter", "layout", "formula", "page", "undo", "redo" };

/// `chat.imageTypes` (§6c): the pictures a shared chat carries, in that order.
pub const ImageType = enum {
    png,
    jpeg,
    webp,

    pub fn word(self: ImageType) []const u8 {
        return chat_image_types[@backingInt(self)];
    }

    pub fn ext(self: ImageType) []const u8 {
        return switch (self) {
            .png => "png",
            .jpeg => "jpg",
            .webp => "webp",
        };
    }
};
pub const chat_image_types = [_][]const u8{ "image/png", "image/jpeg", "image/webp" };

pub fn imageTypeOf(word: []const u8) ?ImageType {
    for (chat_image_types, 0..) |w, i| if (std.mem.eql(u8, w, word)) return std.enums.fromInt(ImageType, i);
    return null;
}

/// `chat.maxEntryId`: the largest id a shared chat's entry carries.
pub const chat_max_entry_id: i64 = t.int("chat", "maxEntryId");

/// `chat.imageIdPattern` is `^[a-z0-9]{8,32}$`.
pub const chat_image_id_min: usize = 8;
pub const chat_image_id_max: usize = 32;

pub fn isChatImageId(id: []const u8) bool {
    if (id.len < chat_image_id_min or id.len > chat_image_id_max) return false;
    for (id) |c| if (!(std.ascii.isDigit(c) or (c >= 'a' and c <= 'z'))) return false;
    return true;
}

pub const offer_prefix = t.str("code", "offerPrefix");
pub const answer_prefix = t.str("code", "answerPrefix");
pub const secret_bytes: usize = t.int("code", "secretBytes");
pub const max_code_chars: usize = t.int("code", "maxCodeChars");
pub const max_code_json_bytes: usize = t.int("code", "maxJsonBytes");
pub const verify_digits: u32 = t.int("verify", "digits");

/// A name a peer gives itself (§5): control characters removed (`isControl`), at most `max_chars` code points.
pub fn cleanName(out: []u8, name: []const u8, max_chars: usize) []const u8 {
    var n: usize = 0;
    var chars: usize = 0;
    var view = std.unicode.Utf8View.init(name) catch return cleanBytes(out, name, max_chars);
    var it = view.iterator();
    while (it.nextCodepointSlice()) |cp| {
        if (chars == max_chars) break;
        if (isControl(std.unicode.utf8Decode(cp) catch continue)) continue;
        if (n + cp.len > out.len) break;
        @memcpy(out[n..][0..cp.len], cp);
        n += cp.len;
        chars += 1;
    }
    return out[0..n];
}

/// C0, DEL, C1 (CSI U+009B and OSC U+009D drive a terminal as ESC [ and ESC ] do) and the bidi and
/// format controls that reorder what a terminal shows: U+061C, U+200E–U+200F, U+202A–U+202E, U+2066–U+2069.
pub fn isControl(c: u21) bool {
    return c < 0x20 or (c >= 0x7f and c < 0xa0) or c == 0x61c or c == 0x200e or c == 0x200f or
        (c >= 0x202a and c <= 0x202e) or (c >= 0x2066 and c <= 0x2069);
}

fn cleanBytes(out: []u8, name: []const u8, max_chars: usize) []const u8 {
    var n: usize = 0;
    for (name) |c| {
        if (n == max_chars or n == out.len) break;
        if (c < 0x20 or c == 0x7f or c >= 0x80) continue;
        out[n] = c;
        n += 1;
    }
    return out[0..n];
}

/// Room for any cleaned name: four UTF-8 bytes a character of `caps.maxProjectNameChars`.
pub const NameBuf = [4 * t.int("caps", "maxProjectNameChars")]u8;

test "cleanName drops control characters and cuts by characters, not bytes" {
    var buf: NameBuf = undefined;
    try std.testing.expectEqualStrings("Ann", cleanName(&buf, "A\x00n\x1fn\x7f", 64));
    try std.testing.expectEqualStrings("ééé", cleanName(&buf, "éééé", 3));
    try std.testing.expectEqual(Close.leaving, closeOf("whatever"));
    try std.testing.expectEqual(Close.badSecret, closeOf("badSecret"));
}

test "cleanName drops the C1 controls a terminal reads as CSI and OSC" {
    var buf: NameBuf = undefined;
    try std.testing.expectEqualStrings("A31mB", cleanName(&buf, "A\u{9b}31mB", 64));
    try std.testing.expectEqualStrings("0;xé", cleanName(&buf, "\u{9d}0;x\u{80}\u{9f}é", 64));
    try std.testing.expectEqualStrings("\u{a0}", cleanName(&buf, "\u{a0}", 64));
}

test "cleanName drops the bidi and format controls, and counts what it keeps by code point" {
    var buf: NameBuf = undefined;
    const marks = "\u{61c}\u{200e}\u{200f}\u{202a}\u{202b}\u{202c}\u{202d}\u{202e}\u{2066}\u{2067}\u{2068}\u{2069}";
    try std.testing.expectEqualStrings("Annevil", cleanName(&buf, "Ann" ++ marks ++ "evil", 64));
    try std.testing.expectEqualStrings("\u{200d}\u{2065}\u{206a}", cleanName(&buf, "\u{200d}\u{2065}\u{206a}", 64));
    try std.testing.expectEqualStrings("A😀", cleanName(&buf, "\u{202e}A😀B", 2));
}

/// `turn.sessionTtlMinutes`: how long a TURN login is held before it is dropped (§8).
pub const turn_session_ttl_minutes: i64 = t.int("turn", "sessionTtlMinutes");

/// A STUN address (§8, fixtures/pair/addresses.json `stun`): `stun:`, a host (letters, digits, `.`
/// and `-`, or a bracketed IPv6 address) and an optional port 1–65535.
pub fn isStunAddress(text: []const u8) bool {
    return isIceAddress(text, "stun:");
}

/// A TURN address (§8, addresses.json `turn`): `turn:` and the same host and port, so no `turns:`,
/// no `?transport=` and no login in it; libjuice relays over UDP alone.
pub fn isTurnAddress(text: []const u8) bool {
    return isIceAddress(text, "turn:");
}

fn isIceAddress(text: []const u8, scheme: []const u8) bool {
    if (!std.mem.startsWith(u8, text, scheme)) return false;
    const rest = text[scheme.len..];
    var host_end: usize = 0;
    if (rest.len != 0 and rest[0] == '[') {
        const close = std.mem.indexOfScalar(u8, rest, ']') orelse return false;
        for (rest[1..close]) |c| if (!(std.ascii.isHex(c) or c == ':' or c == '.')) return false;
        if (close == 1) return false;
        host_end = close + 1;
    } else {
        while (host_end < rest.len and (std.ascii.isAlphanumeric(rest[host_end]) or rest[host_end] == '.' or rest[host_end] == '-')) host_end += 1;
        if (host_end == 0) return false;
    }
    if (host_end == rest.len) return true;
    if (rest[host_end] != ':') return false;
    const port = rest[host_end + 1 ..];
    if (port.len == 0 or port.len > 5) return false;
    for (port) |c| if (!std.ascii.isDigit(c)) return false;
    const n = std.fmt.parseInt(u32, port, 10) catch return false;
    return n >= 1 and n <= 65535;
}
