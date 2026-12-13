// The piped console (console/loop.zig `runPiped`) fed a real pipe: a line of `LINE_BUF` - 1 bytes
// runs whole, a longer one is refused with its cap and skipped to its newline, and the next line runs.
const std = @import("std");
const loop = @import("../../src/console/loop.zig");
const h = @import("console_harness.zig");
const testing = std.testing;

const Feed = struct {
    fd: std.posix.fd_t,
    bytes: []const u8,

    fn write(self: Feed) void {
        var off: usize = 0;
        while (off < self.bytes.len) {
            const n = std.c.write(self.fd, self.bytes[off..].ptr, self.bytes.len - off);
            if (n <= 0) break;
            off += @intCast(n);
        }
        _ = std.c.close(self.fd);
    }
};

fn count(hay: []const u8, needle: []const u8) usize {
    return std.mem.count(u8, hay, needle);
}

test "a piped line is read up to LINE_BUF - 1 bytes; a longer one is refused and skipped" {
    const a = testing.allocator;
    var rig: h.Loaded = undefined;
    try rig.init(null);
    defer rig.deinit();
    var input: std.ArrayList(u8) = .empty;
    defer input.deinit(a);
    const longest = "longest ";
    try input.appendSlice(a, longest);
    try input.appendNTimes(a, 'x', loop.LINE_BUF - 1 - longest.len);
    try input.appendSlice(a, "\ntoolong ");
    try input.appendNTimes(a, 'y', loop.LINE_BUF);
    try input.appendSlice(a, "\nafter\n");

    const fds = try std.Io.Threaded.pipe2(.{});
    defer _ = std.c.close(fds[0]);
    const t = try std.Thread.spawn(.{}, Feed.write, .{Feed{ .fd = fds[1], .bytes = input.items }});
    loop.runPipedFrom(rig.io(), &rig.session, .{ .handle = fds[0], .flags = .{ .nonblocking = false } });
    t.join();

    const out = rig.cap.text();
    try testing.expectEqual(@as(usize, 1), count(out, "unknown command 'longest'"));
    try testing.expectEqual(@as(usize, 1), count(out, "input line too long (max 65536 bytes)"));
    try testing.expectEqual(@as(usize, 0), count(out, "'toolong'"));
    try testing.expectEqual(@as(usize, 0), count(out, "'yyy"));
    try testing.expectEqual(@as(usize, 1), count(out, "unknown command 'after'"));
}
