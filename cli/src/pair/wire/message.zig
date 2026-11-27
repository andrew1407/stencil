//! One whole pairing message as the reassembler yields it: a JSON object (hello, welcome, bye,
//! event), a validated stream head with its body (request, response), or an empty control frame
//! (cancel, ping, pong). Browser twin: frames.js `#finish`; desktop: PairReassembler.cpp.
const std = @import("std");
const config = @import("../config.zig");
const frame = @import("frame.zig");
const depth = @import("depth.zig");

const Value = std.json.Value;

pub const Message = struct {
    type: config.FrameType,
    stream: u32,
    /// Every byte of the message, owned; `body` slices into it.
    bytes: []u8 = &.{},
    /// The JSON object, or the stream head; null for an empty control message.
    doc: ?std.json.Parsed(Value) = null,
    body: []const u8 = &.{},
    /// A request whose body the host dropped as it arrived (§4): it is answered as a viewer's.
    bodiless: bool = false,

    pub fn deinit(self: *Message, gpa: std.mem.Allocator) void {
        if (self.doc) |*d| d.deinit();
        gpa.free(self.bytes);
        self.* = undefined;
    }

    /// The body, moved to the front of the message's own bytes and taken from it: never a second copy.
    pub fn takeBody(self: *Message, gpa: std.mem.Allocator) ![]u8 {
        const bytes = self.bytes;
        const n = self.body.len;
        std.mem.copyForwards(u8, bytes[0..n], self.body);
        self.bytes = &.{};
        self.body = &.{};
        return gpa.realloc(bytes, n) catch |e| {
            gpa.free(bytes);
            return e;
        };
    }

    pub fn object(self: *const Message) std.json.ObjectMap {
        return self.doc.?.value.object;
    }

    /// A string member of the JSON object or head, else null.
    pub fn str(self: *const Message, key: []const u8) ?[]const u8 {
        const v = self.object().get(key) orelse return null;
        return if (v == .string) v.string else null;
    }

    /// A head's `headers[name]` (names are lower-case on the wire).
    pub fn header(self: *const Message, name: []const u8) ?[]const u8 {
        const h = self.object().get("headers") orelse return null;
        const v = h.object.get(name) orelse return null;
        return v.string;
    }

    pub fn status(self: *const Message) u16 {
        return @intCast(intOf(self.object().get("status").?).?);
    }
};

/// A JSON number that is a whole number, as JS `Number.isInteger` reads it.
pub fn intOf(v: Value) ?i64 {
    return switch (v) {
        .integer => |i| i,
        .float => |f| if (@floor(f) == f and @abs(f) < 9e15) @as(i64, @intFromFloat(f)) else null,
        else => null,
    };
}

/// Strings are copied out of `text`, so a message whose body is taken keeps its head intact.
fn parseObject(gpa: std.mem.Allocator, text: []const u8, max_depth: usize, comptime code: frame.Violation) !std.json.Parsed(Value) {
    if (!depth.within(text, max_depth)) return code;
    var p = std.json.parseFromSlice(Value, gpa, text, .{ .allocate = .alloc_always }) catch |e| return if (e == error.OutOfMemory) e else code;
    if (p.value != .object) {
        p.deinit();
        return code;
    }
    return p;
}

fn isHeaders(v: ?Value) bool {
    const h = v orelse return false;
    if (h != .object) return false;
    for (h.object.values()) |x| if (x != .string) return false;
    return true;
}

fn validHead(t: config.FrameType, o: std.json.ObjectMap) bool {
    if (!isHeaders(o.get("headers"))) return false;
    if (t == .request) {
        const m = o.get("method") orelse return false;
        const p = o.get("path") orelse return false;
        const q = o.get("query") orelse return false;
        return m == .string and p == .string and std.mem.startsWith(u8, p.string, "/") and q == .string;
    }
    const s = intOf(o.get("status") orelse return false) orelse return false;
    return s >= 100 and s <= 599;
}

/// A stream head's JSON object with its fields checked (§3); `badHead` when it is none.
pub fn parseHead(gpa: std.mem.Allocator, t: config.FrameType, text: []const u8, max_depth: usize) !std.json.Parsed(Value) {
    var doc = try parseObject(gpa, text, max_depth, error.badHead);
    if (!validHead(t, doc.value.object)) {
        doc.deinit();
        return error.badHead;
    }
    return doc;
}

/// A whole message from its bytes, which it takes; `head_len` is null for a JSON type.
pub fn finish(gpa: std.mem.Allocator, t: config.FrameType, stream: u32, bytes: []u8, head_len: ?usize, max_depth: usize) !Message {
    errdefer gpa.free(bytes);
    var m = Message{ .type = t, .stream = stream, .bytes = bytes };
    const hl = head_len orelse {
        depth.mendSurrogates(bytes);
        m.doc = try parseObject(gpa, bytes, max_depth, error.badJson);
        return m;
    };
    if (bytes.len < 4 + hl) return error.badHead;
    depth.mendSurrogates(bytes[4..][0..hl]);
    m.doc = try parseHead(gpa, t, bytes[4..][0..hl], max_depth);
    m.body = bytes[4 + hl ..];
    return m;
}

test "finish validates a head's fields before yielding it" {
    const a = std.testing.allocator;
    const text = "{\"status\":204,\"headers\":{}}";
    var m = try finish(a, .response, 1, try frame.streamBody(a, text, "x"), text.len, 64);
    defer m.deinit(a);
    try std.testing.expectEqual(@as(u16, 204), m.status());
    try std.testing.expectEqualStrings("x", m.body);
    const bad = "{\"method\":\"GET\",\"query\":\"\",\"headers\":{}}";
    try std.testing.expectError(error.badHead, finish(a, .request, 1, try frame.streamBody(a, bad, ""), bad.len, 64));
}

test "a taken body is the message's own bytes cut to the body" {
    const a = std.testing.allocator;
    const text = "{\"status\":200,\"headers\":{}}";
    var m = try finish(a, .response, 1, try frame.streamBody(a, text, "pixels"), text.len, 64);
    defer m.deinit(a);
    const body = try m.takeBody(a);
    defer a.free(body);
    try std.testing.expectEqualStrings("pixels", body);
    try std.testing.expectEqual(@as(usize, 0), m.bytes.len);
}

test "a message or a head nested past caps.maxJsonDepth is refused before it is parsed" {
    const a = std.testing.allocator;
    const deep = "{\"a\":[[1]]}";
    try std.testing.expectError(error.badJson, finish(a, .event, 2, try a.dupe(u8, deep), null, 2));
    var ok = try finish(a, .event, 2, try a.dupe(u8, deep), null, 3);
    ok.deinit(a);
    const head = "{\"status\":200,\"headers\":{\"x\":\"[[[[\"}}";
    var m = try finish(a, .response, 1, try frame.streamBody(a, head, ""), head.len, 2);
    m.deinit(a);
    try std.testing.expectError(error.badHead, finish(a, .response, 1, try frame.streamBody(a, head, ""), head.len, 1));
}
