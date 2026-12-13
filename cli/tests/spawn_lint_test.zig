//! Every child process the CLI starts goes through src/safety/child.zig, which takes the user's
//! credentials out of its environment: this lint walks src/ for a spawn written anywhere else.
//! The one exception is a test that makes its own clip with ffmpeg and hands it nothing.
const std = @import("std");
const testing = std.testing;

const spawns = [_][]const u8{ "std.process.spawn(", "std.process.run(", "process.Child.init(", "std.c.fork(", "posix.fork(", "execve" };
const allowed = [_][]const u8{ "safety/child.zig", "inspect/probe.zig" };

test "spawn lint: no source file starts a child process but through safety/child.zig" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var src = std.Io.Dir.cwd().openDir(io, "src", .{ .iterate = true }) catch try std.Io.Dir.cwd().openDir(io, "cli/src", .{ .iterate = true });
    defer src.close(io);
    var walker = try src.walk(a);
    defer walker.deinit();
    var seen: usize = 0;
    var bad: usize = 0;
    while (try walker.next(io)) |e| {
        if (e.kind != .file or !std.mem.endsWith(u8, e.basename, ".zig")) continue;
        const rel = try a.dupe(u8, e.path);
        std.mem.replaceScalar(u8, rel, '\\', '/');
        seen += 1;
        const exempt = for (allowed) |ok| {
            if (std.mem.eql(u8, rel, ok)) break true;
        } else false;
        if (exempt) continue;
        const bytes = try e.dir.readFileAlloc(io, e.basename, a, .limited(4 << 20));
        for (spawns) |word| if (std.mem.indexOf(u8, bytes, word) != null) {
            std.debug.print("spawn lint: src/{s} holds `{s}` — start it through safety/child.zig\n", .{ rel, word });
            bad += 1;
        };
    }
    try testing.expect(seen > 100); // a walk that found no tree proves nothing
    try testing.expectEqual(@as(usize, 0), bad);
}
