// A sender takes turns (contracts/pair/pair-contract.md §3): each request or response stream is a
// lane, every other message shares one, and one frame of each waiting lane leaves in turn — so a
// long body never holds back an event or a short answer, and no stream's frames change order.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const Rig = @import("endpoint_test.zig").Rig;
const testing = std.testing;

/// A body of three loopback frames, each byte its own offset's low bits.
fn long() ![]u8 {
    const body = try testing.allocator.alloc(u8, 2 * (config.chunk_loopback - config.header_bytes) + 7);
    for (body, 0..) |*b, i| b.* = @truncate(i *% 31);
    return body;
}

const Seen = struct { type: config.FrameType, stream: u32, fin: bool };

fn expectOrder(got: []const frame.Frame, want: []const Seen) !void {
    try testing.expectEqual(want.len, got.len);
    for (want, got) |w, g| try testing.expectEqual(w, Seen{ .type = g.type, .stream = g.stream, .fin = g.fin });
}

test "pair lanes: an event and a short answer leave before a long answer's last frame" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    const body = try long();
    const copy = try testing.allocator.dupe(u8, body);
    defer testing.allocator.free(copy);
    r.stall(true);
    try testing.expect(r.ep.queue(.response, 1, body));
    try testing.expect(r.ep.queueCopy(.event, 2, "{\"a\":1}"));
    try testing.expect(r.ep.queueCopy(.response, 3, "short"));
    r.stall(false);
    r.ep.flush();
    var out: [8]frame.Frame = undefined;
    const got = try r.frames(&out);
    try expectOrder(got, &.{
        .{ .type = .response, .stream = 1, .fin = false },
        .{ .type = .event, .stream = 2, .fin = true },
        .{ .type = .response, .stream = 3, .fin = true },
        .{ .type = .response, .stream = 1, .fin = false },
        .{ .type = .response, .stream = 1, .fin = true },
    });
    // The long answer's frames, in the order they left, are its bytes in order.
    var joined: std.ArrayList(u8) = .empty;
    defer joined.deinit(testing.allocator);
    for (got) |f| if (f.stream == 1) try joined.appendSlice(testing.allocator, f.payload);
    try testing.expectEqualSlices(u8, copy, joined.items);
    try testing.expectEqual(@as(usize, 0), r.ep.outbox.items.len);
}

test "pair lanes: two events keep their order, one frame of their lane a round" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    r.stall(true);
    try testing.expect(r.ep.queue(.response, 1, try long()));
    try testing.expect(r.ep.queueCopy(.event, 2, "{\"n\":1}"));
    try testing.expect(r.ep.queueCopy(.event, 4, "{\"n\":2}"));
    r.stall(false);
    r.ep.flush();
    var out: [8]frame.Frame = undefined;
    try expectOrder(try r.frames(&out), &.{
        .{ .type = .response, .stream = 1, .fin = false },
        .{ .type = .event, .stream = 2, .fin = true },
        .{ .type = .response, .stream = 1, .fin = false },
        .{ .type = .event, .stream = 4, .fin = true },
        .{ .type = .response, .stream = 1, .fin = true },
    });
}

test "pair lanes: a cancel never overtakes its own request's frames" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.guest);
    defer r.stop();
    r.stall(true);
    try testing.expect(r.ep.queue(.request, 1, try long()));
    r.ep.cancel(1);
    try testing.expect(r.ep.queueCopy(.request, 3, "short"));
    r.stall(false);
    r.ep.flush();
    var out: [8]frame.Frame = undefined;
    try expectOrder(try r.frames(&out), &.{
        .{ .type = .request, .stream = 1, .fin = false },
        .{ .type = .request, .stream = 3, .fin = true },
        .{ .type = .request, .stream = 1, .fin = false },
        .{ .type = .request, .stream = 1, .fin = true },
        .{ .type = .cancel, .stream = 1, .fin = true },
    });
}

test "pair lanes: a response cancelled while others wait ends with one empty FIN at its turn" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    r.start(.host);
    defer r.stop();
    r.stall(true);
    try testing.expect(r.ep.queue(.response, 1, try long()));
    try testing.expect(r.ep.queue(.response, 3, try long()));
    r.ep.dropResponse(1);
    r.stall(false);
    r.ep.flush();
    var out: [8]frame.Frame = undefined;
    const got = try r.frames(&out);
    try expectOrder(got, &.{
        .{ .type = .response, .stream = 1, .fin = true },
        .{ .type = .response, .stream = 3, .fin = false },
        .{ .type = .response, .stream = 3, .fin = false },
        .{ .type = .response, .stream = 3, .fin = true },
    });
    try testing.expectEqual(@as(usize, 0), got[0].payload.len);
    try testing.expectEqual(@as(usize, 0), r.ep.queuedResponses());
}
