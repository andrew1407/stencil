//! A reply's pictures at the console (llm-chat.md §14.5): written to the working directory under
//! their §14.3 name made free, reported on the `wrote` line, the dropped warning one line, and
//! `/picture` listing, opening and saving them.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const llm = @import("../../src/llm.zig");
const project = @import("../../src/project.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const pictures = @import("../../src/console/llm/pictures.zig");
const picture = @import("../../src/console/llm/picture.zig");
const testing = std.testing;

const png_1x1 = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==";
const from = "stencil_pic_test";

fn serverReply(a: std.mem.Allocator, data: []const []const u8, got: *llm.ReplyPictures) !llm.Extracted {
    var body: std.ArrayList(u8) = .empty;
    defer body.deinit(a);
    try body.appendSlice(a, "{\"text\":\"\",\"images\":[");
    for (data, 0..) |d, i| try body.print(a, "{s}{{\"mediaType\":\"image/png\",\"data\":\"{s}\"}}", .{ if (i == 0) "" else ",", d });
    try body.appendSlice(a, "]}");
    return llm.extractReplyWith(a, .stencil_server, body.items, got);
}

/// A PNG header naming `w`x1, past `maxSide` when `w` is: its signature passes, its size does not.
fn wideB64(buf: []u8, w: u32) []const u8 {
    var raw = [_]u8{ 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 0, 0, 0, 0, 1 };
    std.mem.writeInt(u32, raw[16..20], w, .big);
    return std.base64.standard.Encoder.encode(buf, &raw);
}

fn cleanup(io: std.Io) void {
    const dir = std.Io.Dir.cwd();
    inline for (.{ ".png", " 2.png", ".stencil" }) |suffix| dir.deleteFile(io, from ++ " (generated)" ++ suffix) catch {};
}

test "a pictured blank reply runs no plan, writes its pictures free-named, and says what it dropped" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    const io = testing.io;
    cleanup(io);
    defer cleanup(io);

    var wb: [64]u8 = undefined;
    var got: llm.ReplyPictures = .{};
    defer got.deinit(a);
    const ex = try serverReply(a, &.{ png_1x1, png_1x1, wideB64(&wb, 9000) }, &got);
    defer ex.deinit(a);
    try testing.expect(ex == .text);
    try testing.expectEqual(.done, try pictures.answer(&session, io, ex.text, "draw a cat", &got, from, true));
    try testing.expectEqualStrings(
        "wrote " ++ from ++ " (generated).png (1x1)\nwrote " ++ from ++ " (generated) 2.png (1x1)\n" ++
            "note: 1 picture from the model was dropped (unsupported or too large)\n",
        cap.text(),
    );
    try testing.expectEqual(@as(usize, 2), session.reply_pictures.items.items.len);

    // The next reply's first round lets the earlier pictures go.
    var none: llm.ReplyPictures = .{};
    pictures.keep(&session, io, &none, "", true);
    try testing.expectEqual(@as(usize, 0), session.reply_pictures.items.items.len);
}

test "/picture: lists by number, opens as the working image, saves a project with its description" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a); // 4x4, label "test"
    defer session.deinit();
    const io = testing.io;
    cleanup(io);
    defer cleanup(io);

    var got: llm.ReplyPictures = .{};
    defer got.deinit(a);
    const ex = try serverReply(a, &.{png_1x1}, &got);
    defer ex.deinit(a);
    pictures.keep(&session, io, &got, from, true);

    try picture.doPicture(&session, io, "");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "  1. " ++ from ++ " (generated).png (1x1, picture)") != null);

    try picture.doPicture(&session, io, "save 1 local");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "wrote " ++ from ++ " (generated).stencil (project)") != null);
    const bytes = try std.Io.Dir.cwd().readFileAlloc(io, from ++ " (generated).stencil", a, .limited(1 << 20));
    defer a.free(bytes);
    var proj = try project.parse(a, bytes);
    defer proj.deinit();
    try testing.expectEqualStrings(from ++ " (generated)", proj.name);
    try testing.expectEqualStrings("Generated from \"" ++ from ++ "\"", proj.description);

    try picture.doPicture(&session, io, "save 1 server");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "no server is live") != null);
    try picture.doPicture(&session, io, "open 2");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "there is no picture 2") != null);

    try picture.doPicture(&session, io, "open");
    try testing.expectEqual(@as(usize, 1), session.current().width);
    try testing.expectEqualStrings("test", session.label.?); // the open image keeps its name
}
