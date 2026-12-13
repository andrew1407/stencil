//! A fetched or pulled server layout's cropRect as the console adopts it (layoutJson.parseLayoutInto):
//! {x,y,w,h}, the spelling every GUI writes and common/fixtures/layout/payload.json pins; the legacy
//! {width,height} older uploads carry still reads (canonical keys winning); a rect missing a member is
//! no crop (the whole rotated original).
const std = @import("std");
const layoutJson = @import("../../src/console/session/layoutJson.zig");
const EditState = @import("../../src/console/session/state.zig").EditState;
const fx = @import("../fixture_corpus.zig");
const testing = std.testing;

fn cropOf(layout: []const u8) !?@import("../../src/core.zig").Rect {
    var st = EditState{};
    defer st.deinit(testing.allocator);
    try layoutJson.parseLayoutInto(testing.allocator, layout, &st);
    return st.crop;
}

test "a server layout's canonical cropRect {x,y,w,h} keeps its size" {
    var w = fx.Walk.start();
    defer w.stop();
    for (try w.cases("layout/payload.json")) |case| {
        const want = fx.member(fx.member(case, "expectPayload") orelse continue, "cropRect") orelse continue;
        if (want != .object) continue;
        const doc = try std.json.Stringify.valueAlloc(testing.allocator, .{ .cropRect = want }, .{});
        defer testing.allocator.free(doc);
        const got = (try cropOf(doc)).?;
        try testing.expectEqual(want.object.get("w").?.integer, got.w);
        try testing.expectEqual(want.object.get("h").?.integer, got.h);
        w.walked += 1;
    }
    try testing.expect(w.walked > 0);
}

test "a legacy {width,height} cropRect still reads, canonical wins when both are named, one missing a member is no crop" {
    const legacy = (try cropOf("{\"cropRect\":{\"x\":75,\"y\":0,\"width\":362,\"height\":512}}")).?;
    try testing.expectEqual(@as(i32, 75), legacy.x);
    try testing.expectEqual(@as(i32, 362), legacy.w);
    try testing.expectEqual(@as(i32, 512), legacy.h);
    try testing.expect((try cropOf("{\"cropRect\":{\"x\":0,\"y\":0,\"w\":40}}")) == null);
    const both = (try cropOf("{\"cropRect\":{\"x\":0,\"y\":0,\"w\":40,\"h\":30,\"width\":9,\"height\":9}}")).?;
    try testing.expectEqual(@as(i32, 40), both.w);
    try testing.expectEqual(@as(i32, 30), both.h);
}
