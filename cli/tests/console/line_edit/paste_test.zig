//! A bracketed paste through the line editor, driven over pipes: it lands as one line with its
//! controls made spaces and any escape inside it dropped, and a pasted picture path the host
//! claims becomes a marker.
const std = @import("std");
const le = @import("../../../src/console/line_edit/line_edit.zig");
const Pipes = @import("pipes.zig").Pipes;
const testing = std.testing;

/// A host that claims a pasted path ending `.png` as a picture, and counts what it holds.
const PathHost = struct {
    held: usize = 0,
    fn hooks(self: *PathHost) le.PendingImages {
        return .{ .ctx = self, .paste = paste, .addPath = addPath, .keep = keep, .count = count };
    }
    fn paste(_: *anyopaque, _: []const u8, _: []u8, _: []u8) le.PasteResult {
        return .none;
    }
    fn addPath(ctx: *anyopaque, path: []const u8, _: []const u8, label: []u8) ?usize {
        const self: *PathHost = @ptrCast(@alignCast(ctx));
        if (!std.mem.endsWith(u8, path, ".png")) return null;
        self.held += 1;
        const name = std.fs.path.basename(path);
        @memcpy(label[0..name.len], name);
        return name.len;
    }
    fn keep(ctx: *anyopaque, kept: []const usize) void {
        const self: *PathHost = @ptrCast(@alignCast(ctx));
        self.held = kept.len;
    }
    fn count(ctx: *anyopaque) usize {
        const self: *PathHost = @ptrCast(@alignCast(ctx));
        return self.held;
    }
};

fn readPasted(keys: []const u8, host: ?*PathHost) ![]const u8 {
    const pipes = try Pipes.open();
    defer pipes.close();
    var ed = le.Editor{ .fd_in = pipes.in[0], .fd_out = pipes.out[1], .orig = std.mem.zeroes(std.posix.termios) };
    if (host) |h| ed.pending = h.hooks();
    var hist = le.History{ .gpa = testing.allocator };
    defer hist.deinit();
    const S = struct {
        var buf: [le.max_line]u8 = undefined;
    };
    var armed = false;
    _ = std.c.write(pipes.in[1], keys.ptr, keys.len);
    _ = std.c.close(pipes.in[1]);
    const res = ed.readLine("> ", &S.buf, &hist, &.{}, &armed, "");
    return S.buf[0..res.line];
}

test "a bracketed paste lands as one line: newlines become spaces, an escape inside it is dropped" {
    const line = try readPasted("say \x1b[200~two\nlines\x1b[1mbold\x1b[201~!\r", null);
    try testing.expectEqualStrings("say two linesbold!", line);
}

test "a pasted picture path the host claims becomes its marker; one it declines stays text" {
    var host = PathHost{};
    const claimed = try readPasted("look \x1b[200~/tmp/cat.png\x1b[201~\r", &host);
    try testing.expectEqualStrings("look [Image #1 cat.png] ", claimed);
    try testing.expectEqual(@as(usize, 1), host.held);

    var other = PathHost{};
    const kept = try readPasted("read \x1b[200~/tmp/notes.txt\x1b[201~\r", &other);
    try testing.expectEqualStrings("read /tmp/notes.txt", kept);
    try testing.expectEqual(@as(usize, 0), other.held);
}

test "a paste past max_line fills the line and drops the rest, and a key typed after it adds nothing" {
    const long: [le.max_line + 900]u8 = @splat('b');
    const keys = "\x1b[200~" ++ long ++ "\x1b[201~x\r";
    const line = try readPasted(keys, null);
    try testing.expectEqual(@as(usize, le.max_line), line.len);
    try testing.expect(std.mem.allEqual(u8, line, 'b'));
}
