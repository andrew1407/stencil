//! The zlib stream (RFC 1950) inside a signalling code: deflate on the way out, and an inflate
//! that stops at its cap, so a deflate bomb never unpacks past it (contracts/pair §8).
//! Browser twin: CompressionStream('deflate') in browser/js/net/pair/rtc/codes.js.
const std = @import("std");
const flate = std.compress.flate;

/// `bytes` deflated in a zlib container; owned. One buffer sized past deflate's worst case (stored
/// blocks: 5 bytes a block) takes it, so no copy of the secret is left behind by a growth or a failure.
pub fn deflate(gpa: std.mem.Allocator, bytes: []const u8) ![]u8 {
    const buf = try gpa.alloc(u8, bytes.len + bytes.len / 2 + 256);
    defer wipe(gpa, buf);
    var out: std.Io.Writer = .fixed(buf);
    const window = try gpa.alloc(u8, flate.max_window_len);
    defer wipe(gpa, window);
    var c = flate.Compress.init(&out, window, .zlib, .default) catch return error.OutOfMemory;
    c.writer.writeAll(bytes) catch return error.OutOfMemory;
    c.finish() catch return error.OutOfMemory;
    return gpa.dupe(u8, out.buffered());
}

pub const InflateError = error{ Inflate, TooLarge, OutOfMemory };

/// An offer's payload holds its secret (§9): what held it is wiped before it goes back.
fn wipe(gpa: std.mem.Allocator, bytes: []u8) void {
    std.crypto.secureZero(u8, bytes);
    gpa.free(bytes);
}

/// `bytes` inflated from a zlib container, at most `max` bytes; owned.
pub fn inflateCapped(gpa: std.mem.Allocator, bytes: []const u8, max: usize) InflateError![]u8 {
    var in: std.Io.Reader = .fixed(bytes);
    const window = try gpa.alloc(u8, flate.max_window_len);
    defer wipe(gpa, window);
    var d = flate.Decompress.init(&in, .zlib, window);
    const out = try gpa.alloc(u8, max + 1);
    defer wipe(gpa, out);
    const n = d.reader.readSliceShort(out) catch return error.Inflate;
    if (n > max) return error.TooLarge;
    return gpa.dupe(u8, out[0..n]);
}

test "deflate and the capped inflate round-trip, and the cap holds" {
    const a = std.testing.allocator;
    const z = try deflate(a, "hello hello hello hello");
    defer a.free(z);
    try std.testing.expectEqual(@as(u8, 0x78), z[0]);
    const back = try inflateCapped(a, z, 64);
    defer a.free(back);
    try std.testing.expectEqualStrings("hello hello hello hello", back);
    try std.testing.expectError(error.TooLarge, inflateCapped(a, z, 4));
    try std.testing.expectError(error.Inflate, inflateCapped(a, "\x01\x02\x03\x04\x05\x06", 64));
}

test "incompressible bytes of code.maxJsonBytes fit deflate's one buffer" {
    const a = std.testing.allocator;
    const noise = try a.alloc(u8, 65536);
    defer a.free(noise);
    var prng = std.Random.DefaultPrng.init(7);
    prng.random().bytes(noise);
    const z = try deflate(a, noise);
    defer a.free(z);
    const back = try inflateCapped(a, z, noise.len);
    defer a.free(back);
    try std.testing.expectEqualSlices(u8, noise, back);
}
