//! The one-shot half of the launch URI (uri.zig): spotting one among the arguments and expanding
//! it into `Options` as the flags it stands for — `source` is `-i`, `frame` is `-f`, `blank` with
//! `width`/`height` is `--blank`, `layout` is `-l`, `server`+`id` is `--server -i`, a paired
//! `token` is `--token`, `name` is `--remote-name`. The rest is the console's (apps/inbound.zig).
const std = @import("std");
const uri = @import("uri.zig");
const keys = @import("uriKeys.zig");
const text = @import("uri/text.zig");
const options = @import("options.zig");
const testing = std.testing;

/// An http(s) or stencil: URL carrying a key of the grammar, judged without allocating: a plain
/// picture URL with tracking parameters is not one.
pub fn looksLikeLaunchUri(arg: []const u8) bool {
    const a = std.mem.trim(u8, arg, " \t");
    const web = std.ascii.startsWithIgnoreCase(a, "http://") or std.ascii.startsWithIgnoreCase(a, "https://");
    if (!web and !std.ascii.startsWithIgnoreCase(a, "stencil:")) return false;
    const q = std.mem.indexOfAny(u8, a, "?#") orelse return false;
    var it = std.mem.tokenizeAny(u8, a[q + 1 ..], "&?#");
    while (it.next()) |part| {
        const k = part[0 .. std.mem.indexOfScalar(u8, part, '=') orelse part.len];
        // Folded as uri.zig folds a key (query.js `kebab`), so `llm_provider` and `chatDock` count.
        if (k.len > 48) continue;
        var buf: [1024]u8 = undefined; // room for an ArrayList's first growth (a cache line or more)
        var fba = std.heap.FixedBufferAllocator.init(&buf);
        const folded = text.kebab(fba.allocator(), k) catch continue;
        if (keys.canonicalOf(folded)) |c| if (!std.mem.eql(u8, c, "open")) return true;
    }
    return false;
}

/// Expands a launch URI standing in `-i` (or the positional) into the flags it means; true when
/// it did. A URI naming no picture is left alone, so an image URL is fetched as itself.
pub fn expandOptions(a: std.mem.Allocator, opts: *options.Options) !bool {
    const input = opts.input orelse return false;
    if (!looksLikeLaunchUri(input)) return false;
    const q = (try uri.parse(a, input)) orelse return false;
    const picture = q.picture orelse return false;
    if (opts.no_launch_links) return error.LaunchLinksOff;
    // The link is one source; `--blank` or `--source-site` beside it is the parser's DuplicateSource.
    if (opts.blank != null or opts.source_site != null) return error.DuplicateSource;
    switch (picture) {
        .source => |s| {
            opts.input = s.url;
            if (s.frameIndex()) |f| opts.frame = f;
        },
        .blank => |b| {
            opts.input = null;
            const size = b.sizePx();
            opts.blank = .{ .width = if (size) |s| s[0] else null, .height = if (size) |s| s[1] else null, .color = b.color };
        },
        .server => |s| {
            opts.server = s.url;
            opts.server_from_link = true;
            opts.input = s.id;
        },
        // A `.stencil` URL is the input itself: modeOf then takes the project path, which fetches it.
        .project_file => |url| opts.input = url,
        // A bare ref without a server names a local project, which the one-shot has none of.
        .project => |p| {
            opts.server = q.projectOrigin(p.server) orelse return false;
            opts.server_from_link = true;
            opts.input = p.ref;
        },
    }
    if (q.connect.len > 0 and q.connect[0].token.len > 0) opts.token = q.connect[0].token;
    if (q.layout) |l| opts.layout = l.text();
    if (q.name) |n| opts.remote_name = n;
    return true;
}

test "looksLikeLaunchUri: a grammar key after ? or #, never a plain picture URL" {
    try testing.expect(looksLikeLaunchUri("https://app.example/?source=https://x/a.png"));
    try testing.expect(looksLikeLaunchUri("stencil://open?src=https%3A%2F%2Fx%2Fa.png"));
    try testing.expect(looksLikeLaunchUri("https://app.example/#blank=red"));
    try testing.expect(!looksLikeLaunchUri("https://cdn.example/a.png?v=3&utm_source=tg"));
    try testing.expect(!looksLikeLaunchUri("https://app.example/?open=p_1"));
    try testing.expect(!looksLikeLaunchUri("photo.png"));
    try testing.expect(!looksLikeLaunchUri("file:///tmp/x?source=y"));
    try testing.expect(looksLikeLaunchUri("https://app.example/?llm_provider=ollama"));
    try testing.expect(looksLikeLaunchUri("stencil://open?chatDock=right"));
    try testing.expect(looksLikeLaunchUri("https://app.example/#Main_Color=%23ff0000"));
}

test "expandOptions: a source URI becomes -i -f -l, a blank one --blank, a server one --server -i --token" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();

    var src = options.Options{ .input = "https://app.example/?source=https://x/clip.mp4&frame=12&layout=https://x/l.json&name=Clip" };
    try testing.expect(try expandOptions(a, &src));
    try testing.expectEqualStrings("https://x/clip.mp4", src.input.?);
    try testing.expectEqual(@as(u32, 12), src.frame);
    try testing.expectEqualStrings("https://x/l.json", src.layout.?);
    try testing.expectEqualStrings("Clip", src.remote_name.?);

    var blank = options.Options{ .input = "https://app.example/?blank=%23336699&width=890&height=243" };
    try testing.expect(try expandOptions(a, &blank));
    try testing.expect(blank.input == null);
    try testing.expectEqual(@as(u32, 890), blank.blank.?.width.?);
    try testing.expectEqual(@as(u32, 243), blank.blank.?.height.?);
    try testing.expectEqualStrings("#336699", blank.blank.?.color);

    var server = options.Options{ .input = "https://app.example/#server=http://h:8090&id=p_1&connect=http://h:8090&token=tok" };
    try testing.expect(try expandOptions(a, &server));
    try testing.expectEqualStrings("http://h:8090", server.server.?);
    try testing.expectEqualStrings("p_1", server.input.?);
    try testing.expectEqualStrings("tok", server.token.?);
    try testing.expect(server.server_from_link);
    try testing.expect(!src.server_from_link);

    var project = options.Options{ .input = "https://app.example/?project=localhost:8080/projects/Sketch" };
    try testing.expect(try expandOptions(a, &project));
    try testing.expectEqualStrings("localhost:8080", project.server.?);
    try testing.expectEqualStrings("Sketch", project.input.?);
    try testing.expect(project.server_from_link);
    var bare = options.Options{ .input = "https://app.example/?connect=http://h:8090&project=p_1" };
    try testing.expect(try expandOptions(a, &bare));
    try testing.expectEqualStrings("http://h:8090", bare.server.?);
    try testing.expectEqualStrings("p_1", bare.input.?);
    var local = options.Options{ .input = "https://app.example/?project=Sketch" };
    try testing.expect(!try expandOptions(a, &local));
    var file = options.Options{ .input = "https://app.example/?project=https://cdn.example/p.stencil" };
    try testing.expect(try expandOptions(a, &file));
    try testing.expectEqualStrings("https://cdn.example/p.stencil", file.input.?);
    try testing.expect(file.server == null);
}

test "a launch URI positional is the input, never the output, and clashes with --blank" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const parse = @import("parse.zig").parse;
    const argv = [_][:0]const u8{ "https://app.example/?source=https://x/a.png&frame=2", "out.png" };
    var o = try parse(&argv);
    try testing.expectEqualStrings("https://app.example/?source=https://x/a.png&frame=2", o.input.?);
    try testing.expectEqualStrings("out.png", o.output.?);
    try testing.expect(try expandOptions(arena.allocator(), &o));
    try testing.expectEqualStrings("https://x/a.png", o.input.?);
    const dup = [_][:0]const u8{ "--blank", "10", "10", "stencil://open?src=https%3A%2F%2Fx%2Fa.png" };
    var d = try parse(&dup);
    try testing.expectError(error.DuplicateSource, expandOptions(arena.allocator(), &d));
}

test "expandOptions: a picture URL with grammar-looking parameters but no picture stays an input" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    var o = options.Options{ .input = "https://cdn.example/a.png?width=800&name=big" };
    try testing.expect(!try expandOptions(arena.allocator(), &o));
    try testing.expectEqualStrings("https://cdn.example/a.png?width=800&name=big", o.input.?);
    var plain = options.Options{ .input = "photo.png" };
    try testing.expect(!try expandOptions(arena.allocator(), &plain));
}

test "--no-launch-links refuses a launch link naming a picture and leaves a plain picture URL alone" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const parse = @import("parse.zig").parse;
    const argv = [_][:0]const u8{ "--no-launch-links", "-i", "https://app.example/#server=http://h:8090&id=p_1", "out.png" };
    var o = try parse(&argv);
    try testing.expect(o.no_launch_links);
    try testing.expectError(error.LaunchLinksOff, expandOptions(arena.allocator(), &o));
    try testing.expect(o.server == null);
    var plain = options.Options{ .input = "https://cdn.example/a.png?width=800", .no_launch_links = true };
    try testing.expect(!try expandOptions(arena.allocator(), &plain));
}
