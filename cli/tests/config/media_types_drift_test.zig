//! Drift guard for the media-type canon: src/media/types.zig feeds video.zig's
//! looksLikeVideo and scrape.zig's format normalisation + extension allow-list from
//! common/config/mediaTypes.json. These hold the CLI to the asset's `surfaces.cli` lists
//! and the asset to its own claims (the cli surface list is a subset of the contract set).
const std = @import("std");
const mediaTypes = @import("../../src/media/types.zig");
const video = @import("../../src/media/video.zig");
const scrape = @import("../../src/scrape.zig");
const testing = std.testing;

const media_types_json = @embedFile("mediaTypes.json");

test "the cli video list is surfaces.cli.video, and a subset of the contract set" {
    const a = testing.allocator;
    const parsed = try std.json.parseFromSlice(std.json.Value, a, media_types_json, .{});
    defer parsed.deinit();
    const root = parsed.value.object;
    const cli = root.get("surfaces").?.object.get("cli").?.object.get("video").?.array;
    const contract = root.get("video").?.object.get("extensions").?.array;

    try testing.expectEqual(cli.items.len, mediaTypes.videoExts().len);
    for (cli.items, mediaTypes.videoExts()) |v, dotted| {
        try testing.expectEqualStrings(v.string, dotted[1..]); // the CLI adds the dot
        var known = false;
        for (contract.items) |c| known = known or std.mem.eql(u8, c.string, v.string);
        if (!known) {
            std.debug.print("cli recognises '{s}', which video.extensions does not list\n", .{v.string});
            return error.UnknownVideoExtension;
        }
    }
}

test "looksLikeVideo answers yes for the cli list alone, in any case and before a query" {
    const a = testing.allocator;
    const parsed = try std.json.parseFromSlice(std.json.Value, a, media_types_json, .{});
    defer parsed.deinit();
    const root = parsed.value.object;
    const cli = root.get("surfaces").?.object.get("cli").?.object.get("video").?.array;
    var buf: [64]u8 = undefined;
    for (cli.items) |v| {
        try testing.expect(video.looksLikeVideo(try std.fmt.bufPrint(&buf, "clip.{s}", .{v.string})));
        const upper = std.ascii.upperString(buf[32..][0..v.string.len], v.string);
        try testing.expect(video.looksLikeVideo(try std.fmt.bufPrint(&buf, "https://h/v.{s}?token=1", .{upper})));
    }
    // In the contract set but not the CLI's: wiring the canon never widens what the CLI takes.
    for (root.get("video").?.object.get("extensions").?.array.items) |c| {
        var listed = false;
        for (cli.items) |v| listed = listed or std.mem.eql(u8, v.string, c.string);
        if (!listed) try testing.expect(!video.looksLikeVideo(try std.fmt.bufPrint(&buf, "clip.{s}", .{c.string})));
    }
    try testing.expect(!video.looksLikeVideo("photo.png"));
}

test "format normalisation keeps the asset's three rewrites, in order" {
    const want = [_][2][]const u8{
        .{ "jpeg", "jpg" }, .{ "svg+xml", "svg" }, .{ "quicktime", "mov" },
    };
    const got = mediaTypes.normalizations();
    try testing.expectEqual(want.len, got.len);
    for (want, got) |w, g| {
        try testing.expectEqualStrings(w[0], g[0]);
        try testing.expectEqualStrings(w[1], g[1]);
    }
    var buf: [16]u8 = undefined;
    try testing.expectEqualStrings("jpg", scrape.formatOf(&buf, "https://h/a.JPEG"));
    try testing.expectEqualStrings("svg", scrape.formatOf(&buf, "data:image/svg+xml;base64,AA"));
    try testing.expectEqualStrings("mov", scrape.formatOf(&buf, "data:video/quicktime,AA"));
    try testing.expectEqualStrings("x-jpg", scrape.formatOf(&buf, "data:image/x-jpeg,AA"));
}

test "the extension allow-list is the asset's pattern, still 2-5 characters" {
    const a = testing.allocator;
    const parsed = try std.json.parseFromSlice(std.json.Value, a, media_types_json, .{});
    defer parsed.deinit();
    try testing.expectEqualStrings("^[a-z0-9]{2,5}$", parsed.value.object.get("extensionPattern").?.string);

    try testing.expect(!mediaTypes.extLenOk(1));
    try testing.expect(mediaTypes.extLenOk(2) and mediaTypes.extLenOk(5));
    try testing.expect(!mediaTypes.extLenOk(6));
    var buf: [16]u8 = undefined;
    try testing.expectEqualStrings("", scrape.formatOf(&buf, "https://h/a.j")); // 1 char
    try testing.expectEqualStrings("png", scrape.formatOf(&buf, "https://h/a.png"));
    try testing.expectEqualStrings("", scrape.formatOf(&buf, "https://h/a.toolong")); // 7 chars
}

test "the data: prefixes come from the asset" {
    try testing.expectEqualStrings("image/", mediaTypes.imagePrefix());
    try testing.expectEqualStrings("video/", mediaTypes.videoPrefix());
}

test "a .stencil file's image is labelled by projectImage: its override, image/<ext>, else the fallback" {
    const parsed = try std.json.parseFromSlice(std.json.Value, testing.allocator, media_types_json, .{});
    defer parsed.deinit();
    const root = parsed.value.object;
    const project = root.get("projectImage").?.object;
    const overrides = root.get("mimeOverrides").?.object;
    var buf: [64]u8 = undefined;
    for (project.get("extensions").?.array.items) |v| {
        const want = if (overrides.get(v.string)) |o| o.string else try std.fmt.bufPrint(&buf, "image/{s}", .{v.string});
        try testing.expectEqualStrings(want, mediaTypes.projectImageMime(v.string));
        try testing.expectEqualStrings(want, mediaTypes.projectImageMime(std.ascii.upperString(buf[32..][0..v.string.len], v.string)));
    }
    try testing.expectEqualStrings(project.get("fallback").?.string, mediaTypes.projectImageMime("tiff"));
}
