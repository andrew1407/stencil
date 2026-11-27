// The shared chat between two pairings inside one process (contracts/pair/pair-contract.md §6c): a
// message is 409 until the host shares, the guest is sent the transcript and each entry after, its own
// message reaches the host by name (a viewer's too, the one write it may make), an empty one is 400,
// stopping says so; `caps.maxChatPending` wait at most, each answered with the access its sender has
// by then. Browser twin: browser/tests/net/pair/sharedChat.test.js.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const rigMod = @import("rig.zig");
const testing = std.testing;

fn nextChat(r: *rigMod.Rig, base: []const u8) !pair.guestChat.Event {
    const t0 = std.Io.Clock.now(.awake, r.io()).toMilliseconds();
    while (true) {
        if (pair.exchange.takeChat(testing.allocator, base)) |e| return e;
        if (std.Io.Clock.now(.awake, r.io()).toMilliseconds() - t0 > 5000) return error.Timeout;
        try r.io().sleep(.fromMilliseconds(10), .awake);
    }
}

fn postChat(client: *server.Client, text: []const u8) !void {
    const body = try std.json.Stringify.valueAlloc(testing.allocator, .{ .text = text }, .{});
    defer testing.allocator.free(body);
    testing.allocator.free(try client.request(.POST, "/pair/chat", body, "application/json"));
}

test "pair chat: the host's transcript reaches a viewer guest, whose message reaches the host" {
    var r = rigMod.Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const l = r.links();
    try r.host.admitLink(l[0], "s3cret"); // an invite's default: a viewer
    try r.guest.joinLink(l[1], "s3cret");
    try r.waitFor(r.guest, .joined);
    const base = r.guest.status().address();
    var client = try server.connect(testing.allocator, r.io(), base, null);
    defer client.deinit();

    try testing.expectError(error.Conflict, postChat(&client, "hi"));
    r.host.chatEntry(.{ .id = 1, .role = .user, .text = "dropped" });
    try testing.expect(!r.host.chatShared());

    r.host.shareChat(true, &.{.{ .id = 1, .role = .user, .text = "hello", .by = "Host Mac" }});
    var on = try nextChat(&r, base);
    defer on.deinit(testing.allocator);
    try testing.expectEqual(@as(?bool, true), on.on);
    var first = try nextChat(&r, base);
    defer first.deinit(testing.allocator);
    try testing.expectEqualStrings("hello", first.text);
    try testing.expectEqualStrings("Host Mac", first.by);
    var status = try nextChat(&r, base);
    defer status.deinit(testing.allocator);
    try testing.expectEqual(@as(?bool, false), status.ready); // after the transcript, whether its assistant answers
    r.host.chatStatus(true);
    var now = try nextChat(&r, base);
    defer now.deinit(testing.allocator);
    try testing.expectEqual(@as(?bool, true), now.ready);
    r.host.chatEntry(.{ .id = 2, .role = .assistant, .text = "Hi!", .by = "ignored" });
    var reply = try nextChat(&r, base);
    defer reply.deinit(testing.allocator);
    try testing.expectEqual(@as(u32, 2), reply.id);
    try testing.expectEqualStrings("", reply.by);

    try postChat(&client, "  may I?  ");
    var post = r.host.takeChatPost(testing.allocator).?;
    defer post.deinit(testing.allocator);
    try testing.expectEqualStrings("may I?", post.text);
    try testing.expectEqualStrings("Guest Box", post.name);
    try testing.expectEqual(pair.config.Access.view, post.access);
    try testing.expectError(error.HttpFailed, postChat(&client, "   "));

    r.host.shareChat(false, &.{});
    var off = try nextChat(&r, base);
    defer off.deinit(testing.allocator);
    try testing.expectEqual(@as(?bool, false), off.on);
    try testing.expect(r.host.takeChatPost(testing.allocator) == null);
}

fn postRaw(client: *server.Client, body: []const u8) !void {
    testing.allocator.free(try client.request(.POST, "/pair/chat", body, "application/json"));
}

test "pair chat: one guest's messages wait up to caps.maxChatPendingPerGuest, each taken with its sender's access by then" {
    var r = rigMod.Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const l = r.links();
    try r.host.admitLink(l[0], "s3cret");
    try r.guest.joinLink(l[1], "s3cret");
    try r.waitFor(r.guest, .joined);
    var client = try server.connect(testing.allocator, r.io(), r.guest.status().address(), null);
    defer client.deinit();
    r.host.shareChat(true, &.{});

    try testing.expectError(error.HttpFailed, postRaw(&client, "{\"text\":7}"));
    try testing.expectEqual(@as(u32, 400), server.lastReject().?.status);
    const cap = (pair.config.Caps{}).maxChatPendingPerGuest;
    for (0..cap) |_| try postChat(&client, "one of many");
    try testing.expectError(error.HttpFailed, postChat(&client, "one too many"));
    try testing.expectEqual(@as(u32, 429), server.lastReject().?.status);

    try testing.expect(r.host.guestAccess(1, .edit));
    var first = r.host.takeChatPost(testing.allocator).?;
    defer first.deinit(testing.allocator);
    try testing.expectEqual(pair.config.Access.edit, first.access);
    try testing.expectError(error.HttpFailed, postChat(&client, "still being answered"));
    r.host.chatPostDone();
    try postChat(&client, "room again");

    try testing.expect(r.host.removeGuest(1));
    try r.waitFor(r.guest, .ended);
    try testing.expect(r.host.takeChatPost(testing.allocator) == null);
    r.host.lock();
    defer r.host.unlock();
    try testing.expectEqual(@as(usize, 0), r.host.host.?.chat.posts.items.len);
    try testing.expect(!r.host.host.?.chat.answering);
}
