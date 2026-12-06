//! A GIF takes the video path (mediaTypes.json `surfaces.cli.animated`): `-i x.gif -f N` reaches
//! ffmpeg with the gif demuxer allowed, never stb, whose GIF reader is compiled out. With ffmpeg on
//! PATH the frame decodes; without it the run fails with the video path's own error.
const std = @import("std");
const sources = @import("../../src/pipeline/sources.zig");
const video = @import("../../src/media/video.zig");
const image = @import("../../src/media/image.zig");
const report = @import("../../src/report/report.zig");
const child = @import("../../src/safety/child.zig");
const testing = std.testing;

const gif_b64 = "R0lGODlhAQABAIAAAAAAAP///yH5BAAAAAAALAAAAAABAAEAAAICRAEAOw==";

fn mute(_: *anyopaque, _: report.Severity, _: []const u8) void {}

const Argv = struct {
    var saw_gif_demuxer = false;
    fn run(_: std.mem.Allocator, _: std.Io, o: std.process.RunOptions, _: u32, _: usize) child.RunError!std.process.RunResult {
        for (o.argv, 0..) |arg, i| if (i > 0 and std.mem.eql(u8, o.argv[i - 1], "-format_whitelist")) {
            var it = std.mem.tokenizeScalar(u8, arg, ',');
            while (it.next()) |d| saw_gif_demuxer = saw_gif_demuxer or std.mem.eql(u8, d, "gif");
        };
        return error.FileNotFound;
    }
};

test "a .gif looks like video, yet --probe keeps reading its header; ffmpeg may demux it" {
    try testing.expect(video.looksLikeVideo("clip.gif") and video.looksLikeVideo("https://h/a.GIF?x=1"));
    try testing.expect(video.looksAnimated("clip.gif") and !video.looksAnimated("clip.mp4"));
    try testing.expect(!video.looksLikeVideo("photo.png"));
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var ctx: u8 = 0;
    report.install(.{ .ctx = &ctx, .emitFn = mute });
    defer report.uninstall();
    Argv.saw_gif_demuxer = false;
    try testing.expectError(video.Error.FfmpegMissing, video.extractFrameWith(testing.allocator, threaded.io(), "a.gif", 0, false, Argv.run));
    try testing.expect(Argv.saw_gif_demuxer);
}

test "a GIF input reaches ffmpeg: its frame decodes, or the missing-ffmpeg error says why" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var ctx: u8 = 0;
    report.install(.{ .ctx = &ctx, .emitFn = mute });
    defer report.uninstall();

    var gif: [64]u8 = undefined;
    const n = try std.base64.standard.Decoder.calcSizeForSlice(gif_b64);
    try std.base64.standard.Decoder.decode(gif[0..n], gif_b64);

    const path = "stencil_gif_video_in.gif";
    const dir = std.Io.Dir.cwd();
    try dir.writeFile(io, .{ .sub_path = path, .data = gif[0..n] });
    defer dir.deleteFile(io, path) catch {};
    const png = sources.loadSource(a, io, path, 0) catch |e| {
        try testing.expectEqual(@as(anyerror, video.Error.FfmpegMissing), e);
        return;
    };
    defer a.free(png);
    var img = try image.decode(a, png);
    defer img.deinit(a);
    try testing.expectEqual(@as(usize, 1), img.width);
    try testing.expectEqual(@as(usize, 1), img.height);
}
