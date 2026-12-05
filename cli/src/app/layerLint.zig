//! The import-direction lint over src/: a file imports its own layer or one to its left
//! (cli/ARCHITECTURE.md, Layers), and the presentation layer may also reach app/, beyond the frozen
//! allowance below, which only shrinks — an entry that no longer occurs fails until it is deleted.
const std = @import("std");
const lint = @import("lint.zig");
const testing = std.testing;

/// Each top-level area's layer, left to right.
const layers = [_]struct { []const u8, u8 }{
    .{ "core", 0 },      .{ "json", 0 },   .{ "report", 0 },  .{ "imageHeader", 0 }, .{ "args", 1 },
    .{ "params", 1 },    .{ "net", 2 },    .{ "pair", 2 },    .{ "server", 2 },      .{ "safety", 2 },
    .{ "pipeline", 3 },  .{ "script", 3 }, .{ "media", 3 },   .{ "inspect", 3 },     .{ "scrape", 3 },
    .{ "clipboard", 3 }, .{ "llm", 4 },    .{ "console", 5 }, .{ "project", 5 },     .{ "app", 6 },
    .{ "main", 7 },      .{ "bench", 7 },
};

/// Imports against the direction that stand today: none.
const allowance = [_][]const u8{};

fn areaOf(rel: []const u8) []const u8 {
    const head = rel[0 .. std.mem.indexOfScalar(u8, rel, '/') orelse rel.len];
    return if (std.mem.endsWith(u8, head, ".zig")) head[0 .. head.len - ".zig".len] else head;
}

fn layerOf(area: []const u8) ?u8 {
    for (layers) |l| if (std.mem.eql(u8, l[0], area)) return l[1];
    return null;
}

/// `spec` imported from `rel`, as a path under src/; null when it leaves src/.
fn resolve(buf: []u8, rel: []const u8, spec: []const u8) ?[]const u8 {
    var parts: [16][]const u8 = undefined;
    var n: usize = 0;
    var dirs = std.mem.splitScalar(u8, rel, '/');
    while (dirs.next()) |d| if (dirs.peek() != null) {
        if (n == parts.len) return null;
        parts[n] = d;
        n += 1;
    };
    var it = std.mem.splitScalar(u8, spec, '/');
    while (it.next()) |p| {
        if (std.mem.eql(u8, p, ".")) continue;
        if (std.mem.eql(u8, p, "..")) {
            if (n == 0) return null;
            n -= 1;
        } else {
            if (n == parts.len) return null;
            parts[n] = p;
            n += 1;
        }
    }
    var w: std.Io.Writer = .fixed(buf);
    for (parts[0..n], 0..) |p, i| w.print("{s}{s}", .{ if (i == 0) "" else "/", p }) catch return null;
    return w.buffered();
}

/// Whether the import from `rel` to `target` points the allowed way.
fn allowed(rel: []const u8, target: []const u8) bool {
    const from = areaOf(rel);
    const to = areaOf(target);
    if (std.mem.eql(u8, from, to)) return true;
    if (std.mem.eql(u8, to, "app") and lint.isPresentation(rel)) return true;
    const lf = layerOf(from) orelse return false;
    const lt = layerOf(to) orelse return false;
    return lt <= lf;
}

test "layering: every import points left, beyond the frozen allowance, which only shrinks" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var src_dir = std.Io.Dir.cwd().openDir(io, "src", .{ .iterate = true }) catch
        try std.Io.Dir.cwd().openDir(io, "cli/src", .{ .iterate = true });
    defer src_dir.close(io);

    var used: [allowance.len]bool = @splat(false);
    var seen: usize = 0;
    var failures: usize = 0;
    var walker = try src_dir.walk(a);
    defer walker.deinit();
    while (try walker.next(io)) |e| {
        if (e.kind != .file or !std.mem.endsWith(u8, e.basename, ".zig")) continue;
        const rel = try a.dupe(u8, e.path);
        std.mem.replaceScalar(u8, rel, '\\', '/');
        const prod = lint.productionPart(try e.dir.readFileAlloc(io, e.basename, a, .limited(4 << 20)));
        seen += 1;
        if (layerOf(areaOf(rel)) == null) {
            std.debug.print("LAYER: src/{s} is in no layer — name its area in app/layerLint.zig\n", .{rel});
            failures += 1;
        }
        var i: usize = 0;
        while (std.mem.indexOfPos(u8, prod, i, "@import(\"")) |at| {
            i = at + 1;
            const start = at + "@import(\"".len;
            const end = std.mem.indexOfScalarPos(u8, prod, start, '"') orelse break;
            const spec = prod[start..end];
            if (!std.mem.endsWith(u8, spec, ".zig")) continue;
            var buf: [256]u8 = undefined;
            const target = resolve(&buf, rel, spec) orelse continue;
            if (allowed(rel, target)) continue;
            const edge = try std.fmt.allocPrint(a, "{s} -> {s}", .{ rel, target });
            const k: ?usize = for (allowance, 0..) |x, n| {
                if (std.mem.eql(u8, x, edge)) break n;
            } else null;
            if (k) |n| used[n] = true else {
                std.debug.print("LAYER BREAK: src/{s} imports src/{s}, a layer to its right\n", .{ rel, target });
                failures += 1;
            }
        }
    }
    for (allowance, used) |x, u| if (!u) {
        std.debug.print("STALE ALLOWANCE: '{s}' no longer occurs — delete it\n", .{x});
        failures += 1;
    };
    try testing.expect(seen >= 30);
    try testing.expectEqual(@as(usize, 0), failures);
}

test "layering: how an import resolves and which way it may point" {
    var buf: [256]u8 = undefined;
    try testing.expectEqualStrings("app/logo.zig", resolve(&buf, "console/line_edit/paste.zig", "../../app/logo.zig").?);
    try testing.expectEqualStrings("scrape/filter.zig", resolve(&buf, "scrape/run.zig", "filter.zig").?);
    try testing.expectEqualStrings("net/shown.zig", resolve(&buf, "main.zig", "net/shown.zig").?);
    try testing.expect(resolve(&buf, "main.zig", "../x.zig") == null);
    try testing.expect(allowed("scrape/run.zig", "net/fetchPool.zig"));
    try testing.expect(allowed("pair/host/pictures.zig", "imageHeader/sniff.zig"));
    try testing.expect(!allowed("net/send.zig", "console/session.zig"));
    try testing.expect(allowed("params/parse.zig", "app/logo.zig")); // presentation
    try testing.expect(!allowed("media/video.zig", "app/logo.zig"));
}
