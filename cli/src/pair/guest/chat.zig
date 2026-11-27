//! The host's shared chat as a guest takes it (contracts/pair/pair-contract.md §6c): `chat` turns the
//! host's transcript on or off, `chatEntry` adds or replaces one entry; anything malformed is dropped.
//! Browser twin: browser/js/net/pair/chat.js; desktop PairChat.hpp.
const std = @import("std");
const config = @import("../config.zig");
const hostChat = @import("../host/chat.zig");
const message = @import("../wire/message.zig");

pub const Role = hostChat.Role;

/// A picture an entry shows (§6c), read from the host by its id.
pub const Image = struct {
    id_buf: [config.chat_image_id_max]u8 = undefined,
    id_len: usize = 0,
    type: config.ImageType,

    pub fn id(self: *const Image) []const u8 {
        return self.id_buf[0..self.id_len];
    }
};

/// One event, owned: `on` set for a `chat` event, else the entry.
pub const Event = struct {
    on: ?bool = null,
    /// Set for a `chatStatus` event: whether the host's assistant answers.
    ready: ?bool = null,
    id: u32 = 0,
    role: Role = .assistant,
    text: []u8 = &.{},
    by: []u8 = &.{},
    pending: bool = false,
    images: []Image = &.{},

    pub fn deinit(self: *Event, gpa: std.mem.Allocator) void {
        gpa.free(self.text);
        gpa.free(self.by);
        gpa.free(self.images);
        self.* = undefined;
    }
};

/// Events not yet taken by the session, oldest first; past a transcript and its `on`, the oldest go.
pub const Queue = struct {
    items: std.ArrayList(Event) = .empty,

    pub fn deinit(self: *Queue, gpa: std.mem.Allocator) void {
        for (self.items.items) |*e| e.deinit(gpa);
        self.items.deinit(gpa);
    }

    pub fn take(self: *Queue, gpa: std.mem.Allocator, o: std.json.ObjectMap, caps: config.Caps) void {
        var e = parse(gpa, o, caps) catch return;
        self.items.append(gpa, e) catch return e.deinit(gpa);
        while (self.items.items.len > caps.maxChatEntries + 1) {
            var old = self.items.orderedRemove(0);
            old.deinit(gpa);
        }
    }

    pub fn pop(self: *Queue) ?Event {
        if (self.items.items.len == 0) return null;
        return self.items.orderedRemove(0);
    }
};

fn parse(gpa: std.mem.Allocator, o: std.json.ObjectMap, caps: config.Caps) !Event {
    const kind = if (o.get("type")) |v| (if (v == .string) v.string else "") else "";
    if (std.mem.eql(u8, kind, "chat")) {
        const on = o.get("on") orelse return error.Dropped;
        if (on != .bool) return error.Dropped;
        return .{ .on = on.bool, .text = try gpa.alloc(u8, 0), .by = try gpa.alloc(u8, 0) };
    }
    if (std.mem.eql(u8, kind, "chatStatus")) {
        const ready = o.get("ready") orelse return error.Dropped;
        if (ready != .bool) return error.Dropped;
        return .{ .ready = ready.bool, .text = try gpa.alloc(u8, 0), .by = try gpa.alloc(u8, 0) };
    }
    if (!std.mem.eql(u8, kind, "chatEntry")) return error.Dropped;
    const id = message.intOf(o.get("id") orelse return error.Dropped) orelse return error.Dropped;
    if (id < 1 or id > config.chat_max_entry_id) return error.Dropped;
    const role = std.meta.stringToEnum(Role, str(o, "role") orelse return error.Dropped) orelse return error.Dropped;
    const text = str(o, "text") orelse return error.Dropped;
    const by = str(o, "by") orelse return error.Dropped;
    const pending = o.get("pending") orelse return error.Dropped;
    if (pending != .bool) return error.Dropped;
    var nb: config.NameBuf = undefined;
    const images = try imagesOf(gpa, o.get("images"), caps);
    errdefer gpa.free(images);
    const t = try gpa.dupe(u8, hostChat.cut(text, caps.maxChatChars));
    errdefer gpa.free(t);
    return .{ .id = @intCast(id), .role = role, .text = t, .by = try gpa.dupe(u8, config.cleanName(&nb, by, caps.maxNameChars)), .pending = pending.bool, .images = images };
}

/// §6c: absent, or an array of at most `caps.maxChatImages` `{id, type}` with the pattern's id and a known type.
fn imagesOf(gpa: std.mem.Allocator, v: ?std.json.Value, caps: config.Caps) ![]Image {
    const arr = v orelse return &.{};
    if (arr != .array or arr.array.items.len > caps.maxChatImages) return error.Dropped;
    for (arr.array.items) |item| {
        if (item != .object) return error.Dropped;
        if (!config.isChatImageId(str(item.object, "id") orelse "")) return error.Dropped;
        _ = config.imageTypeOf(str(item.object, "type") orelse "") orelse return error.Dropped;
    }
    const out = try gpa.alloc(Image, arr.array.items.len);
    for (arr.array.items, out) |item, *img| {
        const id = str(item.object, "id").?;
        img.* = .{ .id_len = id.len, .type = config.imageTypeOf(str(item.object, "type").?).? };
        @memcpy(img.id_buf[0..id.len], id);
    }
    return out;
}

fn str(o: std.json.ObjectMap, key: []const u8) ?[]const u8 {
    const v = o.get(key) orelse return null;
    return if (v == .string) v.string else null;
}

test "a guest takes a well-formed chat event and drops the rest" {
    const a = std.testing.allocator;
    var q: Queue = .{};
    defer q.deinit(a);
    for ([_][]const u8{
        "{\"type\":\"chat\",\"on\":true}",
        "{\"type\":\"chat\",\"on\":1}",
        "{\"type\":\"chatEntry\",\"id\":3.0,\"role\":\"user\",\"text\":\"hi\",\"by\":\"A\\u0001nn\",\"pending\":false}",
        "{\"type\":\"chatEntry\",\"id\":2147483649,\"role\":\"user\",\"text\":\"x\",\"by\":\"\",\"pending\":false}",
        "{\"type\":\"chatEntry\",\"id\":2.5,\"role\":\"user\",\"text\":\"x\",\"by\":\"\",\"pending\":false}",
        "{\"type\":\"chatEntry\",\"id\":0,\"role\":\"user\",\"text\":\"x\",\"by\":\"\",\"pending\":false}",
        "{\"type\":\"chatEntry\",\"id\":4,\"role\":\"system\",\"text\":\"x\",\"by\":\"\",\"pending\":false}",
        "{\"type\":\"chatEntry\",\"id\":5,\"role\":\"assistant\",\"text\":\"x\",\"by\":\"\"}",
        "{\"type\":\"chatEntry\",\"id\":6,\"role\":\"assistant\",\"text\":\"x\",\"by\":\"\",\"pending\":false,\"images\":[{\"id\":\"BAD-ID-1\",\"type\":\"image/png\"}]}",
        "{\"type\":\"chatEntry\",\"id\":7,\"role\":\"assistant\",\"text\":\"x\",\"by\":\"\",\"pending\":false,\"images\":[{\"id\":\"abcd1234\",\"type\":\"image/gif\"}]}",
        "{\"type\":\"chatEntry\",\"id\":8,\"role\":\"assistant\",\"text\":\"x\",\"by\":\"\",\"pending\":false,\"images\":{}}",
        "{\"type\":\"chatEntry\",\"id\":9,\"role\":\"assistant\",\"text\":\"x\",\"by\":\"\",\"pending\":false,\"images\":[{\"id\":\"abcd1234\",\"type\":\"image/webp\"}]}",
    }) |raw| {
        var p = try std.json.parseFromSlice(std.json.Value, a, raw, .{});
        defer p.deinit();
        q.take(a, p.value.object, .{});
    }
    try std.testing.expectEqual(@as(usize, 3), q.items.items.len);
    var on = q.pop().?;
    defer on.deinit(a);
    try std.testing.expectEqual(@as(?bool, true), on.on);
    var e = q.pop().?;
    defer e.deinit(a);
    try std.testing.expectEqualStrings("Ann", e.by);
    try std.testing.expectEqual(@as(u32, 3), e.id);
    try std.testing.expectEqual(@as(usize, 0), e.images.len);
    var pic = q.pop().?;
    defer pic.deinit(a);
    try std.testing.expectEqualStrings("abcd1234", pic.images[0].id());
    try std.testing.expectEqual(config.ImageType.webp, pic.images[0].type);
}

test "a guest drops an entry naming more pictures than caps.maxChatImages" {
    const a = std.testing.allocator;
    var q: Queue = .{};
    defer q.deinit(a);
    const raw = "{\"type\":\"chatEntry\",\"id\":1,\"role\":\"user\",\"text\":\"\",\"by\":\"A\",\"pending\":false,\"images\":[{\"id\":\"abcd1234\",\"type\":\"image/png\"},{\"id\":\"abcd1235\",\"type\":\"image/png\"}]}";
    var p = try std.json.parseFromSlice(std.json.Value, a, raw, .{});
    defer p.deinit();
    q.take(a, p.value.object, .{ .maxChatImages = 1 });
    try std.testing.expectEqual(@as(usize, 0), q.items.items.len);
    q.take(a, p.value.object, .{});
    try std.testing.expectEqual(@as(usize, 1), q.items.items.len);
}
