// The host's shared chat and its pictures (contracts/pair/pair-contract.md §6c): a transcript keeps its
// newest entries, guests' messages wait up to caps.maxChatPending, and the pictures entries show are
// held under ids of their own, the oldest going past caps.maxChatImageStore, all going when sharing stops.
const std = @import("std");
const chatMod = @import("../../src/pair/host/chat.zig");
const pictures = @import("../../src/pair/host/pictures.zig");
const responder = @import("../../src/pair/host/responder.zig");
const storeMod = @import("../../src/pair/host/store.zig");
const config = @import("../../src/pair/config.zig");
const testing = std.testing;
const Chat = chatMod.Chat;

const png = "\x89PNG\r\n\x1a\n0123456789";
const jpeg = "\xff\xd8\xff\xc0\x00\x11\x08\x00\x0c\x00\x10abcdefgh";

test "a transcript keeps its newest entries, an id replaced in place of a second" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatEntries = 2, .maxChatChars = 3 } };
    defer c.deinit();
    _ = try c.keep(.{ .id = 1, .role = .user, .text = "héllo", .by = "A\x01nn" });
    try testing.expectEqualStrings("{\"type\":\"chatEntry\",\"id\":1,\"role\":\"user\",\"text\":\"hél\",\"by\":\"Ann\",\"pending\":false}", c.entries.items[0].json);
    _ = try c.keep(.{ .id = 2, .role = .assistant, .text = "…", .by = "x", .pending = true });
    _ = try c.keep(.{ .id = 2, .role = .assistant, .text = "ok" });
    try testing.expectEqual(@as(usize, 2), c.entries.items.len);
    try testing.expect(std.mem.indexOf(u8, c.entries.items[1].json, "\"by\":\"\",\"pending\":false") != null);
    _ = try c.keep(.{ .id = 3, .role = .assistant, .text = "x" });
    try testing.expectEqual(@as(u32, 2), c.entries.items[0].id);
}

test "a replaced entry keeps its place in the transcript; the oldest still goes first past the cap" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatEntries = 3 } };
    defer c.deinit();
    _ = try c.keep(.{ .id = 1, .role = .user, .text = "draw it", .by = "Ann" });
    _ = try c.keep(.{ .id = 2, .role = .assistant, .text = "…", .pending = true });
    _ = try c.keep(.{ .id = 3, .role = .user, .text = "tint it", .by = "Ann" });
    _ = try c.keep(.{ .id = 2, .role = .assistant, .text = "Drawn." });
    try testing.expectEqual(@as(u32, 2), c.entries.items[1].id);
    try testing.expectEqualStrings("Drawn.", c.entries.items[1].text);
    _ = try c.keep(.{ .id = 4, .role = .assistant, .text = "Tinted." });
    try testing.expectEqual(@as(u32, 2), c.entries.items[0].id);
    try testing.expectEqual(@as(u32, 4), c.entries.items[2].id);
}

test "guests' messages wait up to caps.maxChatPending, the one being answered among them" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatPending = 2 } };
    defer c.deinit();
    try c.post(7, "Ann", "hi", &.{});
    try c.post(7, "Ann", "again", &.{});
    try testing.expectEqual(@as(usize, 2), c.waiting());
    var p = c.takePost().?;
    defer p.deinit(a);
    try testing.expectEqualStrings("hi", p.text);
    try testing.expectEqual(@as(usize, 2), c.waiting());
    c.setOn(false);
    try testing.expectEqual(@as(usize, 1), c.waiting());
    c.answering = false;
    try testing.expectEqual(@as(usize, 0), c.waiting());
}

fn idOf(a: std.mem.Allocator, json: []const u8, n: usize) ![]u8 {
    var p = try std.json.parseFromSlice(std.json.Value, a, json, .{});
    defer p.deinit();
    return a.dupe(u8, p.value.object.get("images").?.array.items[n].object.get("id").?.string);
}

fn get(c: *Chat, tokens: *responder.Tokens, bearer: []const u8, path: []const u8) !responder.Response {
    var s = storeMod.Store{ .gpa = testing.allocator, .io = testing.io };
    defer s.deinit();
    return responder.respond(testing.allocator, &s, .{ .tokens = tokens, .access = .view, .chat = c }, .{ .method = "GET", .path = path, .authorization = bearer });
}

test "an entry's pictures are held under their own ids, read by a viewer, and go when sharing stops" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatImages = 2 } };
    defer c.deinit();
    c.setOn(true);
    const json = try c.keep(.{ .id = 4, .role = .user, .text = "", .by = "Ann", .images = &.{ .{ .type = .png, .bytes = png }, .{ .type = .jpeg, .bytes = jpeg }, .{ .type = .png, .bytes = png } } });
    try testing.expect(std.mem.indexOf(u8, json, "\"type\":\"image/png\"},{\"id\":\"") != null);
    try testing.expect(std.mem.endsWith(u8, json, "\"type\":\"image/jpeg\"}]}"));
    try testing.expectEqual(@as(usize, 2), c.pictures.held.items.len);
    const id = try idOf(a, json, 1);
    defer a.free(id);
    try testing.expect(config.isChatImageId(id));

    var tokens: responder.Tokens = .{};
    const bearer = try std.fmt.allocPrint(a, "Bearer {s}", .{tokens.mint(testing.io)});
    defer a.free(bearer);
    const path = try std.fmt.allocPrint(a, "/pair/chat/images/{s}", .{id});
    defer a.free(path);
    const res = try get(&c, &tokens, bearer, path);
    defer res.deinit(a); // the picture's bytes are shared with the store, not a copy
    try testing.expectEqual(@as(u16, 200), res.status);
    try testing.expectEqualStrings("image/jpeg", res.content_type);
    try testing.expect(res.nosniff);
    try testing.expectEqualStrings(jpeg, res.body);
    const extra = try std.fmt.allocPrint(a, "{s}/x", .{path});
    defer a.free(extra);
    const deeper = try get(&c, &tokens, bearer, extra);
    defer a.free(deeper.body);
    try testing.expectEqual(@as(u16, 404), deeper.status);

    c.setOn(false);
    try testing.expectEqual(@as(usize, 0), c.pictures.held.items.len);
    try testing.expectEqual(@as(usize, 0), c.entries.items.len);
    c.setOn(true);
    const gone = try get(&c, &tokens, bearer, path);
    defer a.free(gone.body);
    try testing.expectEqual(@as(u16, 404), gone.status);
}

test "past caps.maxChatImageStore the oldest picture goes, its entry keeping the id; pictures leave with their entries" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatImageStore = 2 * png.len, .maxChatEntries = 2 } };
    defer c.deinit();
    c.setOn(true);
    const first = try idOf(a, try c.keep(.{ .id = 1, .role = .user, .text = "a", .images = &.{.{ .type = .png, .bytes = png }} }), 0);
    defer a.free(first);
    _ = try c.keep(.{ .id = 2, .role = .user, .text = "b", .images = &.{.{ .type = .png, .bytes = png }} });
    _ = try c.keep(.{ .id = 3, .role = .assistant, .text = "c", .images = &.{.{ .type = .png, .bytes = png }} });
    try testing.expect(c.pictures.get(first) == null);
    try testing.expectEqual(@as(usize, 2), c.pictures.held.items.len);
    try testing.expectEqual(@as(u32, 2), c.entries.items[0].id);
    _ = try c.keep(.{ .id = 4, .role = .assistant, .text = "d" });
    try testing.expectEqual(@as(usize, 1), c.pictures.held.items.len);
    try testing.expectEqual(png.len, c.pictures.total);
    _ = try c.keep(.{ .id = 3, .role = .assistant, .text = "c again" });
    try testing.expectEqual(@as(usize, 0), c.pictures.total);
}

test "a guest's posted pictures wait with its message, decoded, and go with it" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{} };
    defer c.deinit();
    c.setOn(true);
    var s = storeMod.Store{ .gpa = a, .io = testing.io };
    defer s.deinit();
    var tokens: responder.Tokens = .{};
    const bearer = try std.fmt.allocPrint(a, "Bearer {s}", .{tokens.mint(testing.io)});
    defer a.free(bearer);
    const body = "{\"text\":\"\",\"images\":[{\"type\":\"image/jpeg\",\"data\":\"/9j/wAARCAAMABBhYmNkZWZnaA==\"}]}";
    const res = try responder.respond(a, &s, .{ .tokens = &tokens, .chat = &c, .name = "Ann" }, .{ .method = "POST", .path = "/pair/chat", .authorization = bearer, .body = body });
    defer a.free(res.body);
    try testing.expectEqual(@as(u16, 202), res.status);
    const bad = try responder.respond(a, &s, .{ .tokens = &tokens, .chat = &c }, .{ .method = "POST", .path = "/pair/chat", .authorization = bearer, .body = "{\"text\":7,\"images\":[{\"type\":\"image/jpeg\",\"data\":\"/9j/wAARCAAMABBhYmNkZWZnaA==\"}]}" });
    defer a.free(bad.body);
    try testing.expectEqual(@as(u16, 400), bad.status);
    var p = c.takePost().?;
    defer p.deinit(a);
    try testing.expectEqualStrings("", p.text);
    try testing.expectEqual(pictures.ImageType.jpeg, p.images[0].type);
    try testing.expectEqualStrings(jpeg, p.images[0].bytes);
    try testing.expectEqual(@as(usize, 0), c.pictures.held.items.len);
}

test "a busy chat answers 429 before it parses or decodes the message it was sent" {
    const a = testing.allocator;
    var c = Chat{ .gpa = a, .io = testing.io, .caps = .{ .maxChatPending = 1 } };
    defer c.deinit();
    c.setOn(true);
    try c.post(7, "Ann", "first", &.{});
    var tokens: responder.Tokens = .{};
    const bearer = try std.fmt.allocPrint(a, "Bearer {s}", .{tokens.mint(testing.io)});
    defer a.free(bearer);
    var s = storeMod.Store{ .gpa = a, .io = testing.io };
    defer s.deinit();
    const res = try responder.respond(a, &s, .{ .tokens = &tokens, .chat = &c, .link = 9 }, .{ .method = "POST", .path = "/pair/chat", .authorization = bearer, .body = "{not json" });
    defer a.free(res.body);
    try testing.expectEqual(@as(u16, 429), res.status);
}
