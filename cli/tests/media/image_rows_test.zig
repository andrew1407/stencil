//! The row-banded transforms of src/media/imageRows.zig against core's whole-image calls: the bands
//! must be byte-identical to one serial pass, the tilt's included.
const std = @import("std");
const testing = std.testing;
const core = @import("../../src/core.zig");
const imageRows = @import("../../src/media/imageRows.zig");
const c = @import("../../src/core/cApi.zig");

// A gradient big enough to cross imageRows.min_parallel_pixels, so the banded path really runs.
fn gradient(a: std.mem.Allocator, w: usize, h: usize) ![]u8 {
    const buf = try a.alloc(u8, w * h * 4);
    for (0..h) |y| for (0..w) |x| {
        const i = (y * w + x) * 4;
        buf[i + 0] = @truncate(x);
        buf[i + 1] = @truncate(y);
        buf[i + 2] = @truncate(x ^ y);
        buf[i + 3] = 255;
    };
    return buf;
}

test "banded crop/rotate/mirror/filter/contour match the whole-image calls byte for byte" {
    const a = testing.allocator;
    const w = 600;
    const h = 500;
    const src = try gradient(a, w, h);
    defer a.free(src);
    try testing.expect(w * h > imageRows.min_parallel_pixels); // the bands really are used

    const rect = core.Rect{ .x = 7, .y = 11, .w = 400, .h = 300 };
    const banded_crop = try a.alloc(u8, 400 * 300 * 4);
    defer a.free(banded_crop);
    const serial_crop = try a.alloc(u8, 400 * 300 * 4);
    defer a.free(serial_crop);
    imageRows.crop(src, w, h, rect, banded_crop);
    core.cropImageRGBA(src, w, h, rect, serial_crop);
    try testing.expectEqualSlices(u8, serial_crop, banded_crop);

    const banded_rot = try a.alloc(u8, w * h * 4);
    defer a.free(banded_rot);
    const serial_rot = try a.alloc(u8, w * h * 4);
    defer a.free(serial_rot);
    imageRows.rotate(src, w, h, 1, banded_rot);
    core.rotateImageRGBA(src, w, h, 1, serial_rot);
    try testing.expectEqualSlices(u8, serial_rot, banded_rot);

    imageRows.mirror(src, w, h, banded_rot);
    core.mirrorImageRGBA(src, w, h, serial_rot);
    try testing.expectEqualSlices(u8, serial_rot, banded_rot);

    const banded_px = try a.dupe(u8, src);
    defer a.free(banded_px);
    const serial_px = try a.dupe(u8, src);
    defer a.free(serial_px);
    imageRows.filter("bw", banded_px, w, h, .{ .r = 0, .g = 0, .b = 0, .a = 255 });
    core.applyFilter("bw", serial_px, w * h, .{ .r = 0, .g = 0, .b = 0, .a = 255 });
    try testing.expectEqualSlices(u8, serial_px, banded_px);

    @memcpy(banded_px, src);
    @memcpy(serial_px, src);
    imageRows.contour(a, banded_px, w, h);
    core.applyContour(serial_px, w, h);
    try testing.expectEqualSlices(u8, serial_px, banded_px);
}

test "a banded tilt matches one serial pass, keeps the size and clears the uncovered corners" {
    const a = testing.allocator;
    const w = 600;
    const h = 500;
    const src = try gradient(a, w, h);
    defer a.free(src);
    const banded = try a.alloc(u8, w * h * 4);
    defer a.free(banded);
    const serial = try a.alloc(u8, w * h * 4);
    defer a.free(serial);
    const t = core.turn.Turn{ .degrees = 30, .dx = 5, .dy = -3 };
    imageRows.turn(src, w, h, t, banded);
    const arr = [3]f64{ t.degrees, t.dx, t.dy };
    c.stencil_cli_turnImageRows(src.ptr, w, h, &arr, serial.ptr, 0, h);
    try testing.expectEqualSlices(u8, serial, banded);
    try testing.expectEqual(@as(u8, 0), banded[3]); // the top-left corner is uncovered
    try testing.expectEqual(@as(u8, 255), banded[((h / 2) * w + w / 2) * 4 + 3]);
    imageRows.turn(src, w, h, .{}, banded); // identity copies
    try testing.expectEqualSlices(u8, src, banded);
}
