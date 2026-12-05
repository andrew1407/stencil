//! The cli's events-feed frames over common/fixtures/server/feed.json: its hello is a corpus hello,
//! every corpus event decodes into an Event, and no notice is taken for one.
const std = @import("std");
const edit = @import("../../src/server/edit.zig");
const fx = @import("../fixture_corpus.zig");
const rig = @import("corpus_rig.zig");
const testing = std.testing;

test "server corpus: the feed hello is a corpus hello; events decode, notices never do" {
    const a = testing.allocator;
    var w = fx.Walk.start();
    defer w.stop();
    const feed = try fx.loadJson(w.alloc(), w.io(), "server/feed.json");
    const hello = try edit.helloFrame(a, feed.object.get("token").?.string, "", "c_walker");
    defer a.free(hello);
    const sent = try std.json.parseFromSlice(std.json.Value, a, hello[0 .. hello.len - 1], .{});
    defer sent.deinit();
    for (feed.object.get("hellos").?.array.items) |h| {
        if (std.mem.eql(u8, h.object.get("name").?.string, "empty-project")) try testing.expect(rig.jsonEql(h.object.get("frame").?, sent.value));
    }
    for (feed.object.get("notices").?.array.items) |n| {
        const raw = try std.json.Stringify.valueAlloc(a, n.object.get("frame").?, .{});
        defer a.free(raw);
        try testing.expectEqual(null, try edit.parseEvent(a, raw));
    }
    for (feed.object.get("events").?.array.items) |e| {
        const frame = e.object.get("frame").?.object;
        const raw = try std.json.Stringify.valueAlloc(a, e.object.get("frame").?, .{});
        defer a.free(raw);
        var ev = (try edit.parseEvent(a, raw)).?;
        defer ev.deinit(a);
        const p = frame.get("project").?.object;
        try testing.expectEqualStrings(p.get("id").?.string, ev.id);
        try testing.expectEqualStrings(p.get("name").?.string, ev.name);
        try testing.expectEqual(p.get("version").?.integer, ev.version);
        try testing.expectEqual(p.get("updatedAt").?.integer, ev.updated_at);
        try testing.expectEqual(std.mem.eql(u8, frame.get("event").?.string, "deleted"), ev.deleted);
    }
}
