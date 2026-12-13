//! A reply's clips at the console (llm-chat.md §14.6): written as they came under their §14.3 name,
//! the `wrote` line carrying the frame size the container names (none when it names none),
//! `/picture` listing each kind, and `open` taking a clip's first frame through ffmpeg, or saying
//! why it cannot.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const llm = @import("../../src/llm.zig");
const report = @import("../../src/report/report.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const pictures = @import("../../src/console/llm/pictures.zig");
const picture = @import("../../src/console/llm/picture.zig");
const testing = std.testing;

const gif_1x1 = "R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==";
const mp4_bare = "AAAAGGZ0eXBpc29tAAACAGlzb21pc28y"; // an ftyp box alone: no track names a size
const from = "stencil_clip_test";

fn mute(_: *anyopaque, _: report.Severity, _: []const u8) void {}

fn cleanup(io: std.Io) void {
    const dir = std.Io.Dir.cwd();
    inline for (.{ ".gif", ".mp4" }) |suffix| dir.deleteFile(io, from ++ " (generated)" ++ suffix) catch {};
}

test "clips are written as they came, sized from their header, listed by kind, opened by their first frame" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var ctx: u8 = 0;
    report.install(.{ .ctx = &ctx, .emitFn = mute });
    defer report.uninstall();
    var session = try fixture.testSession(a); // 4x4, label "test"
    defer session.deinit();
    const io = testing.io;
    cleanup(io);
    defer cleanup(io);

    const body = "{\"text\":\"\",\"images\":[{\"mediaType\":\"image/gif\",\"data\":\"" ++ gif_1x1 ++
        "\"},{\"mediaType\":\"video/mp4\",\"data\":\"" ++ mp4_bare ++ "\"}]}";
    var got: llm.ReplyPictures = .{};
    defer got.deinit(a);
    const ex = try llm.extractReplyWith(a, .stencil_server, body, &got);
    defer ex.deinit(a);
    try testing.expectEqual(@as(usize, 2), got.images.items.len);
    _ = try pictures.answer(&session, io, ex.text, "animate", &got, from, true);
    try testing.expectEqualStrings("wrote " ++ from ++ " (generated).gif (1x1)\nwrote " ++ from ++ " (generated).mp4\n", cap.text());
    const gif_on_disk = try std.Io.Dir.cwd().readFileAlloc(io, from ++ " (generated).gif", a, .limited(1 << 10));
    defer a.free(gif_on_disk);
    try testing.expectEqualStrings("GIF89a", gif_on_disk[0..6]);

    try picture.doPicture(&session, io, "");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "  1. " ++ from ++ " (generated).gif (1x1, clip)\n") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "  2. " ++ from ++ " (generated).mp4 (clip)\n") != null);

    try picture.doPicture(&session, io, "open 2"); // a box with no frames: ffmpeg finds none, or is absent
    try testing.expect(std.mem.indexOf(u8, cap.text(), "could not take a frame from the clip") != null);

    try picture.doPicture(&session, io, "open 1");
    // Without ffmpeg the frame is never taken: the test says it stopped here, not that it passed.
    if (std.mem.indexOf(u8, cap.text(), "ffmpeg is not on PATH") != null) return error.SkipZigTest;
    try testing.expectEqual(@as(usize, 1), session.current().width);
    try testing.expectEqualStrings("test", session.label.?);
}

test "a clip's maxSide check reads its header; one past it is dropped at decode" {
    const a = testing.allocator;
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var raw = [_]u8{ 'G', 'I', 'F', '8', '9', 'a', 0xFF, 0xFF, 0x01, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00 };
    var b64: [32]u8 = undefined;
    const img: llm.ReplyImage = .{ .media_type = "image/gif", .data = @constCast(std.base64.standard.Encoder.encode(&b64, &raw)) };
    try testing.expectError(error.Unmeasured, pictures.write(a, testing.io, tmp.dir, "wide", img));
    raw[6] = 2;
    raw[7] = 0;
    const p = try pictures.write(a, testing.io, tmp.dir, "small", .{ .media_type = "image/gif", .data = @constCast(std.base64.standard.Encoder.encode(&b64, &raw)) });
    defer a.free(p.path);
    defer a.free(p.bytes);
    try testing.expectEqualStrings("small.gif", p.path);
    try testing.expect(p.clip and p.width == 2 and p.height == 1);
}
