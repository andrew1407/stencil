//! What both directions need to shell out: the error set, the size cap, the scratch PNG
//! path in the per-user temp dir, and running a tool with "not installed" told apart from
//! a real failure.
const std = @import("std");
const builtin = @import("builtin");
const child = @import("../safety/child.zig");

pub const Error = error{ Unsupported, ToolMissing, NoImage, Failed };

pub const MAX_IMAGE = 64 << 20; // 64 MiB cap on a clipboard image

// $TMPDIR with any trailing slash trimmed, else /tmp — not a predictable name in a world-writable
// dir. Scratch filenames carry the PID, so concurrent CLI instances never collide.
pub fn tmpDir() []const u8 {
    if (builtin.os.tag == .windows) {
        const t = std.c.getenv("TEMP") orelse std.c.getenv("TMP") orelse return ".";
        return std.mem.trimEnd(u8, std.mem.span(t), "\\/");
    }
    const t = std.c.getenv("TMPDIR") orelse return "/tmp";
    return std.mem.trimEnd(u8, std.mem.span(t), "/");
}

// A scratch PNG path of our own, in the per-user temp dir and carrying the PID.
pub fn scratchPath(gpa: std.mem.Allocator, comptime name: []const u8) ![]u8 {
    const sep: []const u8 = if (builtin.os.tag == .windows) "\\" else "/";
    return gpa.print("{s}{s}stencil_clip_{s}.{d}.png", .{ tmpDir(), sep, name, std.c.getpid() });
}

/// Read an image off the clipboard as owned PNG bytes (caller frees). `NoImage` when the
/// clipboard holds no picture (and no picture FILE) — the ordinary "nothing to paste" case.

// Run a tool, mapping "not installed" to ToolMissing and a non-zero exit to Failed.
pub fn runOrFail(gpa: std.mem.Allocator, io: std.Io, argv: []const []const u8) !void {
    const res = child.run(gpa, io, .{ .argv = argv }, child.helper_timeout_ms, 64 << 10) catch |e| switch (e) {
        error.FileNotFound => return Error.ToolMissing,
        else => return e,
    };
    defer gpa.free(res.stderr);
    defer gpa.free(res.stdout);
    if (!exitedOk(res.term)) return Error.Failed;
}

/// `sh -c` line `cmd` with its tools' stdout and stderr on /dev/null: wl-copy and xclip fork a
/// server to hold the selection, and one holding our pipes keeps `run` waiting out its deadline.
pub fn detachedLine(gpa: std.mem.Allocator, comptime cmd: []const u8, args: anytype) ![]u8 {
    return gpa.print("{{ " ++ cmd ++ "; }} >/dev/null 2>&1", args);
}

/// `s` with backslashes and single quotes escaped, so it can sit inside a '…' JS literal.
pub fn escapeJs(gpa: std.mem.Allocator, s: []const u8) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    for (s) |c| {
        if (c == '\\' or c == '\'') try out.append(gpa, '\\');
        try out.append(gpa, c);
    }
    return out.toOwnedSlice(gpa);
}

pub fn exitedOk(term: std.process.Child.Term) bool {
    return switch (term) {
        .exited => |code| code == 0,
        else => false,
    };
}

const testing = std.testing;

test "a tool that forks a server holding our pipes does not hold the copy to its deadline" {
    if (builtin.os.tag == .windows) return error.SkipZigTest;
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const line = try detachedLine(a, "(sleep {d} &)", .{5});
    defer a.free(line);
    try testing.expectEqualStrings("{ (sleep 5 &); } >/dev/null 2>&1", line);
    const start = std.Io.Clock.awake.now(io);
    try runOrFail(a, io, &.{ "sh", "-c", line });
    try testing.expect(start.durationTo(std.Io.Clock.awake.now(io)).toMilliseconds() < 3_000);
}
