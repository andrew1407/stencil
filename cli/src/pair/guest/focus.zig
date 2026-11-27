//! The host's focus as a guest takes it (contracts/pair/pair-contract.md §6a): `projectId` null or
//! 1 to `caps.maxIdChars` characters, none a space, a control or `/`; `name` cut to
//! `caps.maxProjectNameChars` without control characters; any other focus event is dropped.
//! Browser twin: `focusOf` in tunnel.js.
const std = @import("std");
const config = @import("../config.zig");

pub const Focus = struct {
    /// Null while the host's editor shows nothing; owned.
    project_id: ?[]u8,
    name: []u8,

    pub fn deinit(self: *Focus, gpa: std.mem.Allocator) void {
        if (self.project_id) |p| gpa.free(p);
        gpa.free(self.name);
        self.* = undefined;
    }
};

/// The newest focus not yet taken by the session.
pub const Latest = struct {
    unread: ?Focus = null,

    pub fn deinit(self: *Latest, gpa: std.mem.Allocator) void {
        if (self.unread) |*f| f.deinit(gpa);
        self.unread = null;
    }

    pub fn take(self: *Latest, gpa: std.mem.Allocator, o: std.json.ObjectMap, caps: config.Caps) void {
        const f = parse(gpa, o, caps) catch return;
        self.deinit(gpa);
        self.unread = f;
    }

    /// The focus to follow, the caller's now; null when none came since the last pop.
    pub fn pop(self: *Latest) ?Focus {
        const f = self.unread;
        self.unread = null;
        return f;
    }
};

fn parse(gpa: std.mem.Allocator, o: std.json.ObjectMap, caps: config.Caps) !Focus {
    const id_v = o.get("projectId") orelse return error.Dropped;
    var id: ?[]u8 = null;
    switch (id_v) {
        .null => {},
        .string => |s| {
            const n = std.unicode.utf8CountCodepoints(s) catch return error.Dropped;
            if (n == 0 or n > caps.maxIdChars) return error.Dropped;
            for (s) |c| if (c <= 0x20 or c == 0x7f or c == '/') return error.Dropped;
            id = try gpa.dupe(u8, s);
        },
        else => return error.Dropped,
    }
    errdefer if (id) |p| gpa.free(p);
    var nb: config.NameBuf = undefined;
    const raw = if (o.get("name")) |v| (if (v == .string) v.string else "") else "";
    const name = if (id == null) "" else config.cleanName(&nb, raw, caps.maxProjectNameChars);
    return .{ .project_id = id, .name = try gpa.dupe(u8, name) };
}

test "a focus is taken only when its id is null or a short string" {
    const a = std.testing.allocator;
    var latest: Latest = .{};
    defer latest.deinit(a);
    var p = try std.json.parseFromSlice(std.json.Value, a, "{\"type\":\"focus\",\"projectId\":\"p1\",\"name\":\"A\\u0001B\"}", .{});
    defer p.deinit();
    latest.take(a, p.value.object, .{});
    var f = latest.pop().?;
    defer f.deinit(a);
    try std.testing.expectEqualStrings("AB", f.name);
    var q = try std.json.parseFromSlice(std.json.Value, a, "{\"projectId\":7}", .{});
    defer q.deinit();
    latest.take(a, q.value.object, .{});
    try std.testing.expect(latest.pop() == null);
}

test "a focus whose id carries a space, a control or a slash is dropped" {
    const a = std.testing.allocator;
    var latest: Latest = .{};
    defer latest.deinit(a);
    for ([_][]const u8{ "p\\u001b]0;x\\u0007", "Budget https://real.server", "p1\\nerror: x", "p\\t1", "p\\u007f", "a/b" }) |id| {
        const json = try std.fmt.allocPrint(a, "{{\"type\":\"focus\",\"projectId\":\"{s}\",\"name\":\"N\"}}", .{id});
        defer a.free(json);
        var p = try std.json.parseFromSlice(std.json.Value, a, json, .{});
        defer p.deinit();
        latest.take(a, p.value.object, .{});
        try std.testing.expect(latest.pop() == null);
    }
}
