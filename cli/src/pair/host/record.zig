//! A shared project as the server's ProjectRecord (server/internal/protocol/project.go): the
//! fields a create or a PUT may name, read from a request body, and the wire form with every
//! omitempty field dropped. Browser twin: browser/js/net/pair/host/store.js `wire`.
const std = @import("std");

const ObjectMap = std.json.ObjectMap;

pub const Record = struct {
    id: []const u8 = "",
    name: []const u8 = "",
    createdAt: i64 = 0,
    updatedAt: i64 = 0,
    expiresAt: i64 = 0,
    hasImage: bool = false,
    imageW: i64 = 0,
    imageH: i64 = 0,
    source: []const u8 = "",
    resource: []const u8 = "",
    color: []const u8 = "",
    keywords: []const []const u8 = &.{},
    description: []const u8 = "",
    blankColor: []const u8 = "",
    blank: bool = false,
    hasResult: bool = false,
    originalHash: []const u8 = "",
    version: i64 = 0,
};

/// A copy whose every string lives in `a`.
pub fn dupe(a: std.mem.Allocator, r: Record) !Record {
    var out = r;
    inline for (.{ "id", "name", "source", "resource", "color", "description", "blankColor", "originalHash" }) |f|
        @field(out, f) = try a.dupe(u8, @field(r, f));
    const kws = try a.alloc([]const u8, r.keywords.len);
    for (kws, r.keywords) |*d, s| d.* = try a.dupe(u8, s);
    out.keywords = kws;
    return out;
}

/// A record and its layout copied into an arena of their own, so that installing them cannot fail.
pub const Staged = struct {
    arena: std.heap.ArenaAllocator,
    record: Record,
    layout: ?[]const u8,

    pub fn init(gpa: std.mem.Allocator, r: Record, layout: ?[]const u8) !Staged {
        var arena = std.heap.ArenaAllocator.init(gpa);
        errdefer arena.deinit();
        const rec = try dupe(arena.allocator(), r);
        const l = if (layout) |x| try arena.allocator().dupe(u8, x) else null;
        return .{ .arena = arena, .record = rec, .layout = l };
    }

    pub fn deinit(self: *Staged) void {
        self.arena.deinit();
    }
};

/// The wire form: `id`, `name`, the times, the image fields and `version` always; the rest only set.
pub fn write(js: *std.json.Stringify, r: Record) !void {
    try js.beginObject();
    inline for (.{ "id", "name", "createdAt", "updatedAt" }) |f| {
        try js.objectField(f);
        try js.write(@field(r, f));
    }
    if (r.expiresAt != 0) {
        try js.objectField("expiresAt");
        try js.write(r.expiresAt);
    }
    inline for (.{ "hasImage", "imageW", "imageH" }) |f| {
        try js.objectField(f);
        try js.write(@field(r, f));
    }
    inline for (.{ "source", "resource", "color" }) |f| try optional(js, f, @field(r, f));
    if (r.keywords.len != 0) {
        try js.objectField("keywords");
        try js.write(r.keywords);
    }
    inline for (.{ "description", "blankColor" }) |f| try optional(js, f, @field(r, f));
    inline for (.{ "blank", "hasResult" }) |f| if (@field(r, f)) {
        try js.objectField(f);
        try js.write(true);
    };
    try optional(js, "originalHash", r.originalHash);
    try js.objectField("version");
    try js.write(r.version);
    try js.endObject();
}

fn optional(js: *std.json.Stringify, comptime name: []const u8, v: []const u8) !void {
    if (v.len == 0) return;
    try js.objectField(name);
    try js.write(v);
}

pub fn toJson(gpa: std.mem.Allocator, r: Record) ![]u8 {
    var out: std.Io.Writer.Allocating = .init(gpa);
    errdefer out.deinit();
    var js: std.json.Stringify = .{ .writer = &out.writer };
    write(&js, r) catch return error.OutOfMemory;
    return out.toOwnedSlice();
}

/// The fields a create names (`server/internal/protocol` CreateProject).
pub const create_fields = .{ "name", "source", "resource", "color", "description", "keywords", "blankColor", "hasImage", "imageW", "imageH", "expiresAt" };
/// The fields a PUT patches; `version` and `layout` are the route's.
pub const patch_fields = .{ "name", "color", "description", "keywords", "blankColor", "expiresAt" };

/// JavaScript's `Number.MAX_SAFE_INTEGER`: the largest whole `expiresAt` every surface holds exactly.
pub const max_safe_int: i64 = (1 << 53) - 1;

/// Whether each named field `o` carries has the server's type (§6): a string, an array of strings, a
/// boolean, a side within 0..`max_side` (`caps.maxRecordSide`), and for `expiresAt` a whole number. A null
/// field is an absent one.
pub fn wellTyped(o: ObjectMap, comptime fields: anytype, max_side: usize) bool {
    inline for (fields) |f| if (o.get(f)) |v| if (v != .null) {
        const T = @FieldType(Record, f);
        const ok = if (T == []const u8)
            v == .string
        else if (T == bool)
            v == .bool
        else if (T == []const []const u8)
            v == .array and allStrings(v.array.items)
        else if (comptime std.mem.eql(u8, f, "expiresAt"))
            (if (asInt(v)) |n| @abs(n) <= max_safe_int else false)
        else if (asInt(v)) |n| n >= 0 and n <= max_side else false;
        if (!ok) return false;
    };
    return true;
}

fn allStrings(items: []const std.json.Value) bool {
    for (items) |it| if (it != .string) return false;
    return true;
}

/// Each named field `o` carries with its type, onto `r`; strings alias `o`, a null or a wrong type is skipped.
pub fn apply(a: std.mem.Allocator, r: *Record, o: ObjectMap, comptime fields: anytype) !void {
    inline for (fields) |f| if (o.get(f)) |v| {
        const T = @TypeOf(@field(r.*, f));
        if (T == []const u8) {
            if (v == .string) @field(r.*, f) = v.string;
        } else if (T == bool) {
            if (v == .bool) @field(r.*, f) = v.bool;
        } else if (T == i64) {
            if (asInt(v)) |n| @field(r.*, f) = n;
        } else if (T == []const []const u8) {
            if (v == .array) r.keywords = try strings(a, v.array.items);
        }
    };
}

/// A JSON number that is a whole number, its text kept (`parse_numbers = false`) or not.
pub fn asInt(v: std.json.Value) ?i64 {
    return switch (v) {
        .integer => |i| i,
        .float => |f| if (@floor(f) == f and @abs(f) < 9e15) @as(i64, @intFromFloat(f)) else null,
        .number_string => |s| std.fmt.parseInt(i64, s, 10) catch {
            const f = std.fmt.parseFloat(f64, s) catch return null;
            return asInt(.{ .float = f });
        },
        else => null,
    };
}

fn strings(a: std.mem.Allocator, items: []const std.json.Value) ![]const []const u8 {
    const out = try a.alloc([]const u8, items.len);
    var n: usize = 0;
    for (items) |it| if (it == .string) {
        out[n] = it.string;
        n += 1;
    };
    return out[0..n];
}

test "the wire form drops what is empty and keeps the always-fields" {
    const a = std.testing.allocator;
    const j = try toJson(a, .{ .id = "p1", .name = "N", .version = 3, .color = "#ff0000" });
    defer a.free(j);
    try std.testing.expectEqualStrings("{\"id\":\"p1\",\"name\":\"N\",\"createdAt\":0,\"updatedAt\":0,\"hasImage\":false,\"imageW\":0,\"imageH\":0,\"color\":\"#ff0000\",\"version\":3}", j);
}

test "a field of the wrong type is told from a null one, which is absent" {
    const a = std.testing.allocator;
    const cases = [_]struct { []const u8, bool }{
        .{ "{\"name\":\"N\",\"keywords\":[\"a\"],\"hasImage\":true,\"imageW\":65535,\"expiresAt\":2.0e3}", true },
        .{ "{\"name\":null,\"keywords\":null,\"imageH\":null}", true },
        .{ "{\"name\":7}", false },
        .{ "{\"keywords\":[\"a\",1]}", false },
        .{ "{\"hasImage\":\"yes\"}", false },
        .{ "{\"imageW\":65536}", false },
        .{ "{\"imageH\":-1}", false },
        .{ "{\"imageW\":1.5}", false },
        .{ "{\"expiresAt\":\"soon\"}", false },
        .{ "{\"expiresAt\":1.5}", false },
        .{ "{\"expiresAt\":9007199254740992}", false },
        .{ "{\"expiresAt\":-9007199254740991}", true },
    };
    var side = try std.json.parseFromSlice(std.json.Value, a, "{\"imageW\":101}", .{});
    defer side.deinit();
    try std.testing.expect(!wellTyped(side.value.object, create_fields, 100) and wellTyped(side.value.object, create_fields, 101));
    for (cases) |c| {
        var p = try std.json.parseFromSlice(std.json.Value, a, c[0], .{ .parse_numbers = false });
        defer p.deinit();
        try std.testing.expectEqual(c[1], wellTyped(p.value.object, create_fields, 65535));
    }
    var r = Record{ .name = "Kept" };
    var p = try std.json.parseFromSlice(std.json.Value, a, "{\"name\":null}", .{});
    defer p.deinit();
    try apply(a, &r, p.value.object, patch_fields);
    try std.testing.expectEqualStrings("Kept", r.name);
}
