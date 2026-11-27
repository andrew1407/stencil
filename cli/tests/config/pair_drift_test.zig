// Pins src/pair/config.zig's lists and patterns to common/config/pair.json (its numbers are read from it),
// and the responder's served file types to common/config/mediaTypes.json `surfaces.server`.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const files = @import("../../src/pair/host/files.zig");
const fx = @import("../fixture_corpus.zig");
const testing = std.testing;

fn int(v: std.json.Value, path: []const u8) i64 {
    var cur = v;
    var it = std.mem.splitScalar(u8, path, '.');
    while (it.next()) |k| cur = cur.object.get(k).?;
    return cur.integer;
}

fn str(v: std.json.Value, path: []const u8) []const u8 {
    var cur = v;
    var it = std.mem.splitScalar(u8, path, '.');
    while (it.next()) |k| cur = cur.object.get(k).?;
    return cur.string;
}

test "pair config: the lists and patterns the table does not hand over match pair.json" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const doc = try std.json.parseFromSliceLeaky(std.json.Value, arena.allocator(), try std.Io.Dir.cwd().readFileAlloc(threaded.io(), "../common/config/pair.json", arena.allocator(), .limited(1 << 20)), .{});
    try testing.expectEqual(int(doc, "caps.maxBodyBytes"), @as(i64, (config.Caps{}).maxBodyBytes));
    try testing.expectEqual(int(doc, "timing.inviteTtlMs"), (config.Timing{}).inviteTtlMs);
    try testing.expectEqualStrings(str(doc, "address.suffix"), config.address_suffix);
    inline for (@typeInfo(config.FrameType).@"enum".field_names) |name|
        try testing.expectEqual(int(doc, "frame.types." ++ name), @as(i64, @backingInt(@field(config.FrameType, name))));
    try testing.expectEqual(@as(usize, 9), doc.object.get("frame").?.object.get("types").?.object.count());
    var pat: [32]u8 = undefined;
    try testing.expectEqualStrings(str(doc, "address.linkIdPattern"), try std.fmt.bufPrint(&pat, "^[a-z0-9]{{{d},{d}}}$", .{ config.link_id_min, config.link_id_max }));
    const ops = doc.object.get("chat").?.object.get("guestOps").?.array.items;
    try testing.expectEqual(ops.len, config.chat_guest_ops.len);
    for (ops, config.chat_guest_ops) |w, o| try testing.expectEqualStrings(w.string, o);
    const types = doc.object.get("chat").?.object.get("imageTypes").?.array.items;
    try testing.expectEqual(types.len, @typeInfo(config.ImageType).@"enum".field_names.len);
    for (types, config.chat_image_types, 0..) |w, o, i| {
        try testing.expectEqualStrings(w.string, o);
        try testing.expectEqualStrings(o, config.imageTypeOf(w.string).?.word());
        try testing.expectEqual(@as(usize, i), @as(usize, @backingInt(config.imageTypeOf(o).?)));
    }
    try testing.expectEqualStrings(str(doc, "chat.imageIdPattern"), try std.fmt.bufPrint(&pat, "^[a-z0-9]{{{d},{d}}}$", .{ config.chat_image_id_min, config.chat_image_id_max }));
    const levels = doc.object.get("access").?.object.get("levels").?.array.items;
    const access = @typeInfo(config.Access).@"enum".field_names;
    try testing.expectEqual(levels.len, access.len);
    for (levels, access) |l, o| try testing.expectEqualStrings(l.string, o);
    try testing.expectEqualStrings(str(doc, "access.default"), @tagName(config.access_default));
    const words = doc.object.get("closeCodes").?.array.items;
    const ours = @typeInfo(config.Close).@"enum".field_names;
    try testing.expectEqual(words.len, ours.len);
    for (words, ours) |w, o| try testing.expectEqualStrings(w.string, o);
}

test "pair config: the responder serves the server's image types with their overrides" {
    var w = fx.Walk.start();
    defer w.stop();
    const doc = try std.json.parseFromSliceLeaky(std.json.Value, w.alloc(), try std.Io.Dir.cwd().readFileAlloc(w.io(), "../common/config/mediaTypes.json", w.alloc(), .limited(1 << 20)), .{});
    const exts = doc.object.get("surfaces").?.object.get("server").?.object.get("image").?.array.items;
    const overrides = doc.object.get("mimeOverrides").?.object;
    try testing.expectEqual(exts.len, files.served_image_exts.len);
    for (exts, files.served_image_exts) |e, ours| {
        try testing.expectEqualStrings(e.string, ours);
        const want = if (overrides.get(e.string)) |o| o.string else try std.fmt.allocPrint(w.alloc(), "image/{s}", .{e.string});
        try testing.expectEqualStrings(want, files.contentTypeForExt(e.string));
    }
    try testing.expectEqualStrings("application/json", files.contentTypeForExt("json"));
}
