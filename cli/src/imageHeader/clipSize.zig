//! A reply clip's frame size (llm-chat.md §14.6) straight from its container header: a GIF's
//! logical screen, an MP4's first visual track (`moov/trak/tkhd`), a WebM's first video track
//! (`Segment/Tracks/TrackEntry/Video` PixelWidth/PixelHeight). Null when the header does not say.
//! Twin of mcp/src/server/tools/prompt/clip_size.rs.
const std = @import("std");
const sniff = @import("sniff.zig");

pub const Size = struct { width: u32, height: u32 };

/// MP4/ISO-BMFF boxes the walk descends into on the way to `tkhd`.
const mp4_path = [_]*const [4]u8{ "moov", "trak" };

/// EBML ids: Segment, Tracks, TrackEntry, Video (descended in that order); PixelWidth, PixelHeight.
const webm_path = [_]u64{ 0x1853_8067, 0x1654_AE6B, 0xAE, 0xE0 };
const pixel_width: u64 = 0xB0;
const pixel_height: u64 = 0xBA;

/// The frame size of `bytes` as `media_type`, when its header carries one.
pub fn frameSize(media_type: []const u8, bytes: []const u8) ?Size {
    const size: Size = if (std.mem.eql(u8, media_type, "video/mp4"))
        mp4Boxes(bytes, 0) orelse return null
    else if (std.mem.eql(u8, media_type, "video/webm")) blk: {
        const wh = webmElements(bytes, 0);
        break :blk .{ .width = wh[0] orelse return null, .height = wh[1] orelse return null };
    } else blk: {
        const s = sniff.sniff(bytes) orelse return null;
        break :blk .{ .width = s.width, .height = s.height };
    };
    return if (size.width > 0 and size.height > 0) size else null;
}

fn be(b: []const u8, at: usize, n: usize) ?u64 {
    if (at > b.len or n > b.len - at) return null;
    var acc: u64 = 0;
    for (b[at .. at + n]) |x| acc = acc << 8 | x;
    return acc;
}

/// Walk the boxes of `b`; `depth` indexes `mp4_path`, past which a `tkhd` answers.
fn mp4Boxes(b: []const u8, depth: usize) ?Size {
    var at: usize = 0;
    while (at + 8 <= b.len) {
        var size: u64 = be(b, at, 4).?;
        const kind = b[at + 4 .. at + 8];
        var header: u64 = 8;
        if (size == 1) {
            size = be(b, at + 8, 8) orelse return null;
            header = 16;
        } else if (size == 0) {
            size = b.len - at;
        }
        if (size < header or size > b.len - at) return null;
        const end: usize = at + @as(usize, @intCast(size));
        const body = b[at + @as(usize, @intCast(header)) .. end];
        const found = if (depth < mp4_path.len)
            (if (std.mem.eql(u8, kind, mp4_path[depth])) mp4Boxes(body, depth + 1) else null)
        else if (std.mem.eql(u8, kind, "tkhd")) tkhdSize(body) else null;
        if (found) |f| return f;
        at = end;
    }
    return null;
}

/// `tkhd`'s width and height, 16.16 fixed point after the version's times and the matrix; a
/// track with no picture (audio) is 0x0, which the walk skips.
fn tkhdSize(body: []const u8) ?Size {
    if (body.len == 0) return null;
    const at: usize = if (body[0] == 1) 88 else 76;
    const w: u32 = @intCast((be(body, at, 4) orelse return null) >> 16);
    const h: u32 = @intCast((be(body, at + 4, 4) orelse return null) >> 16);
    return if (w > 0 and h > 0) .{ .width = w, .height = h } else null;
}

const Vint = struct { value: u64, len: usize };

/// An EBML variable-length number at `at`; `mask` keeps the marker bit off.
fn vint(b: []const u8, at: usize, mask: bool) ?Vint {
    if (at >= b.len) return null;
    const len: usize = @as(usize, @clz(b[at])) + 1;
    if (len > 8) return null;
    const raw = be(b, at, len) orelse return null;
    const keep = (@as(u64, 1) << @intCast(7 * len)) - 1;
    return .{ .value = if (mask) raw & keep else raw, .len = len };
}

/// The first PixelWidth and PixelHeight down `webm_path` from `depth`, an unknown-size element
/// on the path read to the end of `b`.
fn webmElements(b: []const u8, depth: usize) [2]?u32 {
    var out: [2]?u32 = .{ null, null };
    var at: usize = 0;
    while (at < b.len and (out[0] == null or out[1] == null)) {
        const id = vint(b, at, false) orelse break;
        const size = vint(b, at + id.len, true) orelse break;
        const start = at + id.len + size.len;
        const unknown = size.value == (@as(u64, 1) << @intCast(7 * size.len)) - 1;
        const end: usize = if (unknown) b.len else @intCast(@min(@as(u64, start) +| size.value, b.len));
        if (start > end) break;
        const body = b[start..end];
        if (depth < webm_path.len and webm_path[depth] == id.value) {
            const inner = webmElements(body, depth + 1);
            out[0] = out[0] orelse inner[0];
            out[1] = out[1] orelse inner[1];
        } else if (depth == webm_path.len and (id.value == pixel_width or id.value == pixel_height)) {
            const v: ?u32 = if (be(body, 0, @min(body.len, 4))) |x| @intCast(x) else null;
            const slot = if (id.value == pixel_width) &out[0] else &out[1];
            slot.* = slot.* orelse v;
        } else if (unknown) break;
        at = end;
    }
    return out;
}

const testing = std.testing;

fn box(a: std.mem.Allocator, kind: *const [4]u8, body: []const u8) ![]u8 {
    const out = try a.alloc(u8, body.len + 8);
    std.mem.writeInt(u32, out[0..4], @intCast(body.len + 8), .big);
    @memcpy(out[4..8], kind);
    @memcpy(out[8..], body);
    return out;
}

fn tkhd(a: std.mem.Allocator, version: u8, w: u32, h: u32) ![]u8 {
    const at: usize = if (version == 1) 88 else 76;
    const body = try a.alloc(u8, at + 8);
    @memset(body, 0);
    body[0] = version;
    std.mem.writeInt(u32, body[at..][0..4], w << 16, .big);
    std.mem.writeInt(u32, body[at + 4 ..][0..4], h << 16, .big);
    return box(a, "tkhd", body);
}

fn mp4(a: std.mem.Allocator, tracks: []const []const u8) ![]u8 {
    var moov: std.ArrayList(u8) = .empty;
    try moov.appendSlice(a, try box(a, "mvhd", &@as([100]u8, @splat(0))));
    for (tracks) |t| try moov.appendSlice(a, try box(a, "trak", t));
    var file: std.ArrayList(u8) = .empty;
    try file.appendSlice(a, try box(a, "ftyp", "isom\x00\x00\x02\x00isomiso2"));
    try file.appendSlice(a, try box(a, "mdat", &@as([32]u8, @splat(7))));
    try file.appendSlice(a, try box(a, "moov", moov.items));
    return file.items;
}

test "an MP4 answers from its first visual track; one without a sized track or cut short says nothing" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const two = try mp4(a, &.{ try tkhd(a, 0, 0, 0), try tkhd(a, 0, 640, 360) });
    try testing.expectEqual(Size{ .width = 640, .height = 360 }, frameSize("video/mp4", two).?);
    try testing.expectEqual(Size{ .width = 1920, .height = 1080 }, frameSize("video/mp4", try mp4(a, &.{try tkhd(a, 1, 1920, 1080)})).?);
    try testing.expect(frameSize("video/mp4", try mp4(a, &.{try tkhd(a, 0, 0, 0)})) == null);
    const whole = try mp4(a, &.{try tkhd(a, 0, 640, 360)});
    try testing.expect(frameSize("video/mp4", whole[0 .. whole.len - 4]) == null);
    try testing.expect(frameSize("video/mp4", "\x00\x00\x00\x08ftyp") == null);
}

test "a WebM answers from its video track under an unknown-size Segment; a GIF from its screen" {
    const webm = "\x1a\x45\xdf\xa3\x87\x42\x82\x84webm" ++
        "\x18\x53\x80\x67\x01\xff\xff\xff\xff\xff\xff\xff" ++ "\x15\x49\xa9\x66\x86" ++ "\x00\x00\x00\x00\x00\x00" ++
        "\x16\x54\xae\x6b\x8f" ++ "\xae\x8d" ++ "\xd7\x81\x01" ++ "\xe0\x88" ++ "\xb0\x82\x01\x40" ++ "\xba\x82\x00\xf0";
    try testing.expectEqual(Size{ .width = 320, .height = 240 }, frameSize("video/webm", webm).?);
    try testing.expect(frameSize("video/webm", "\x1a\x45\xdf\xa3\x80") == null);
    const stray = "\x1a\x45\xdf\xa3\x80" ++ "\xb0\x81\x09" ++ "\xba\x81\x09";
    try testing.expect(frameSize("video/webm", stray) == null);
    try testing.expectEqual(Size{ .width = 1, .height = 1 }, frameSize("image/gif", "GIF89a\x01\x00\x01\x00\x80\x00\x00").?);
}
