//! The pairing wire's frames (contracts/pair/pair-contract.md §3–§4): a 10-byte big-endian header,
//! a message cut into frames of at most a link's chunk, and the stream body a request or response
//! carries with its request head. Browser twin: browser/js/net/pair/frames.js; corpus common/fixtures/pair/frames.json.
const std = @import("std");
const config = @import("../config.zig");

const FrameType = config.FrameType;
const header = config.header_bytes;

/// A peer's bytes that break §3–§4; each name is the close code it ends the link with.
pub const Violation = error{ badFrame, badFlags, unknownType, unexpectedType, lengthMismatch, frameTooLarge, jsonTooLarge, headTooLarge, bodyTooLarge, badHead, badJson, badStream, tooManyStreams, beforeHello };

/// The close code a violation (or any other failure, `badFrame`) ends a link with.
pub fn closeFor(e: anyerror) config.Close {
    return std.meta.stringToEnum(config.Close, @errorName(e)) orelse .badFrame;
}

pub const Frame = struct {
    type: FrameType,
    stream: u32 = 0,
    fin: bool = true,
    payload: []const u8 = &.{},
};

/// The 10-byte header of a frame carrying `len` payload bytes, into `out`.
pub fn writeHeader(out: []u8, t: FrameType, stream: u32, fin: bool, len: usize) void {
    out[0] = @backingInt(t);
    out[1] = if (fin) config.fin_flag else 0;
    std.mem.writeInt(u32, out[2..6], stream, .big);
    std.mem.writeInt(u32, out[6..10], @intCast(len), .big);
}

/// `f` into `out`, which holds at least `header + f.payload.len` bytes.
pub fn encodeInto(out: []u8, f: Frame) []u8 {
    writeHeader(out, f.type, f.stream, f.fin, f.payload.len);
    @memcpy(out[header..][0..f.payload.len], f.payload);
    return out[0 .. header + f.payload.len];
}

/// One link message as one frame; the payload aliases `bytes`.
pub fn decode(bytes: []const u8, caps: config.Caps) Violation!Frame {
    if (bytes.len > caps.maxFrameBytes) return error.frameTooLarge;
    if (bytes.len < header) return error.badFrame;
    if (std.mem.readInt(u32, bytes[6..10], .big) != bytes.len - header) return error.lengthMismatch;
    const flags = bytes[1];
    if (flags & ~config.fin_flag != 0) return error.badFlags;
    const t = std.enums.fromInt(FrameType, bytes[0]) orelse return error.unknownType;
    return .{ .type = t, .stream = std.mem.readInt(u32, bytes[2..6], .big), .fin = flags & config.fin_flag != 0, .payload = bytes[header..] };
}

/// The frame of the message `first` then `rest` (read as one, so neither is copied whole) that
/// starts at `at.*`, into `out` (at least `max_chunk` bytes), advancing `at`; every frame is full but
/// the last, which carries FIN. An empty message is one empty frame.
pub fn nextFrameOf(out: []u8, t: FrameType, stream: u32, first: []const u8, rest: []const u8, at: *usize, max_chunk: usize) []u8 {
    const total = first.len + rest.len;
    const end = @min(total, at.* + max_chunk - header);
    var n: usize = 0;
    while (at.* + n < end) {
        const i = at.* + n;
        const src = if (i < first.len) first[i..@min(end, first.len)] else rest[i - first.len .. end - first.len];
        @memcpy(out[header + n ..][0..src.len], src);
        n += src.len;
    }
    writeHeader(out, t, stream, end == total, n);
    at.* = end;
    return out[0 .. header + n];
}

/// One request header; its name is sent lower-case.
pub const Header = struct { name: []const u8, value: []const u8 };

/// A request head `{method, path, query, headers}` (§3), header names lower-case.
pub fn writeRequestHead(js: *std.json.Stringify, method: []const u8, path: []const u8, query: []const u8, headers: []const Header) !void {
    try js.beginObject();
    inline for (.{ "method", "path", "query" }, .{ method, path, query }) |k, v| {
        try js.objectField(k);
        try js.write(v);
    }
    try js.objectField("headers");
    try js.beginObject();
    var lower: [64]u8 = undefined;
    for (headers) |h| {
        if (h.name.len > lower.len) return error.TooLarge;
        try js.objectField(std.ascii.lowerString(&lower, h.name));
        try js.write(h.value);
    }
    try js.endObject();
    try js.endObject();
}

/// A stream body: the u32 head length, the head's UTF-8 JSON, then the raw body. Owned.
pub fn streamBody(gpa: std.mem.Allocator, head: []const u8, body: []const u8) ![]u8 {
    const out = try gpa.alloc(u8, 4 + head.len + body.len);
    std.mem.writeInt(u32, out[0..4], @intCast(head.len), .big);
    @memcpy(out[4..][0..head.len], head);
    @memcpy(out[4 + head.len ..], body);
    return out;
}

test "a frame round-trips through its header" {
    var buf: [32]u8 = undefined;
    const bytes = encodeInto(&buf, .{ .type = .event, .stream = 4, .fin = false, .payload = "ab" });
    const f = try decode(bytes, .{});
    try std.testing.expectEqual(FrameType.event, f.type);
    try std.testing.expectEqual(@as(u32, 4), f.stream);
    try std.testing.expect(!f.fin);
    try std.testing.expectEqualStrings("ab", f.payload);
    try std.testing.expectEqual(config.Close.badStream, closeFor(error.badStream));
}

test "a message framed from two parts is cut as one, an empty one as one empty frame" {
    var out: [24]u8 = undefined;
    var at: usize = 0;
    const first = nextFrameOf(&out, .response, 3, "head", "body!", &at, header + 4);
    try std.testing.expectEqualStrings("head", first[header..]);
    try std.testing.expect(first[1] == 0 and at == 4);
    const second = nextFrameOf(&out, .response, 3, "head", "body!", &at, header + 4);
    try std.testing.expectEqualStrings("body", second[header..]);
    const last = nextFrameOf(&out, .response, 3, "head", "body!", &at, header + 4);
    try std.testing.expectEqualStrings("!", last[header..]);
    try std.testing.expect(last[1] == config.fin_flag and at == 9);
    at = 0;
    try std.testing.expectEqual(@as(usize, header), nextFrameOf(&out, .response, 3, "", "", &at, 20).len);
}
