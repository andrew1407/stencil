//! `-v` / `--version`: the flag parses alone and wins over every mode but `--help`, and the block it
//! prints is build.zig.zon's `.version` over common/config/about.json's ecosystem and repository.
const std = @import("std");
const testing = std.testing;
const args = @import("../../src/args.zig");
const about = @import("../../src/app/about.zig");

const zon = @embedFile("../../build.zig.zon");

fn never(_: []const u8) bool {
    return false;
}

fn modeOf(argv: []const [:0]const u8) !args.Mode {
    return args.modeOf(try args.parse(argv), argv.len, never);
}

/// build.zig.zon's top-level `.version` string, read from the manifest's own text.
fn zonVersion() []const u8 {
    const needle = "\n    .version = \"";
    const at = std.mem.indexOf(u8, zon, needle).? + needle.len;
    return zon[at..std.mem.indexOfScalarPos(u8, zon, at, '"').?];
}

test "version: -v and --version select the version mode, alone or over other flags" {
    for ([_][:0]const u8{ "-v", "--version" }) |flag| {
        const alone = [_][:0]const u8{flag};
        try testing.expect((try args.parse(&alone)).version);
        try testing.expectEqual(args.Mode.version, try modeOf(&alone));
        const with = [_][:0]const u8{ "-i", "in.png", "-r", "1", flag, "--console", "out.png" };
        try testing.expectEqual(args.Mode.version, try modeOf(&with));
    }
    const help = [_][:0]const u8{ "--version", "--help" };
    try testing.expectEqual(args.Mode.usage, try modeOf(&help));
    const none = [_][:0]const u8{ "-i", "in.png", "out.png" };
    try testing.expect(!(try args.parse(&none)).version);
}

test "version: the first line is stencil and build.zig.zon's version" {
    try testing.expectEqualStrings(zonVersion(), about.version);
    const first = about.text[0..std.mem.indexOfScalar(u8, about.text, '\n').?];
    const want = try std.fmt.allocPrint(testing.allocator, "stencil {s}", .{zonVersion()});
    defer testing.allocator.free(want);
    try testing.expectEqualStrings(want, first);
}

test "version: the second line is about.json's ecosystem and repository" {
    const Table = struct { ecosystem: []const u8, repository: []const u8 };
    const parsed = try std.json.parseFromSlice(Table, testing.allocator, @embedFile("about.json"), .{ .ignore_unknown_fields = true });
    defer parsed.deinit();
    const want = try std.fmt.allocPrint(testing.allocator, "stencil {s}\n{s} · {s}\n", .{ zonVersion(), parsed.value.ecosystem, parsed.value.repository });
    defer testing.allocator.free(want);

    var buf: [256]u8 = undefined;
    var w = std.Io.Writer.fixed(&buf);
    try about.write(&w);
    try testing.expectEqualStrings(want, w.buffered());
    try testing.expectEqualStrings("DichES", parsed.value.ecosystem);
}
