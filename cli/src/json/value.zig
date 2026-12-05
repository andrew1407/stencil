//! The one guarded reader for JSON another program wrote — a server, a peer, a `.stencil` file, a
//! tool's report: typed member lookups that never cast a number out of its type's range, and the
//! writer that keeps an integral number a JSON integer, as the browser writes it.
const std = @import("std");
const Value = std.json.Value;
const ObjectMap = std.json.ObjectMap;

/// The named member of an object value, or null (also when `v` is no object).
pub fn member(v: Value, key: []const u8) ?Value {
    if (v != .object) return null;
    return v.object.get(key);
}

/// The named member of `obj` when it is a string, else null.
pub fn str(obj: ObjectMap, key: []const u8) ?[]const u8 {
    const v = obj.get(key) orelse return null;
    return if (v == .string) v.string else null;
}

/// A whole number within ±9e15, as JS `Number.isInteger` reads it; a fraction is none.
pub fn whole(v: Value) ?i64 {
    return switch (v) {
        .integer => |i| i,
        .float => |f| if (@floor(f) == f and @abs(f) < 9e15) @as(i64, @intFromFloat(f)) else null,
        else => null,
    };
}

/// A number member as f64, else `fallback`.
pub fn num(obj: ObjectMap, key: []const u8, fallback: f64) f64 {
    const v = obj.get(key) orelse return fallback;
    return switch (v) {
        .integer => |i| @floatFromInt(i),
        .float => |f| f,
        else => fallback,
    };
}

/// A number member truncated toward zero and clamped to `T`, else null; NaN reads as none.
pub fn intAt(comptime T: type, obj: ObjectMap, key: []const u8) ?T {
    const v = obj.get(key) orelse return null;
    return switch (v) {
        .integer => |i| std.math.cast(T, i) orelse (if (i < 0) std.math.minInt(T) else std.math.maxInt(T)),
        .float => |f| if (std.math.isNan(f)) null else clamped(T, f),
        else => null,
    };
}

/// `f` truncated toward zero and held to `T`'s range, NaN as 0: a cast that cannot trap.
pub fn clamped(comptime T: type, f: f64) T {
    if (std.math.isNan(f)) return 0;
    const lo: f64 = @floatFromInt(std.math.minInt(T));
    const hi: f64 = @floatFromInt(std.math.maxInt(T));
    if (f <= lo) return std.math.minInt(T);
    if (f >= hi) return std.math.maxInt(T);
    return @intFromFloat(f);
}

/// An integral value as a JSON integer, so untouched points round-trip byte-identical.
pub fn number(v: f64) Value {
    if (v == @floor(v) and @abs(v) < 1e15) return .{ .integer = @intFromFloat(v) };
    return .{ .float = v };
}

const testing = std.testing;

test "a number past its type's range clamps instead of trapping" {
    const doc = "{\"x\":1e40,\"q\":1e12,\"n\":-1e300,\"f\":2.9,\"s\":\"7\",\"i\":-99999999999}";
    const p = try std.json.parseFromSlice(Value, testing.allocator, doc, .{});
    defer p.deinit();
    const o = p.value.object;
    try testing.expectEqual(@as(?i32, std.math.maxInt(i32)), intAt(i32, o, "x"));
    try testing.expectEqual(@as(?i32, std.math.maxInt(i32)), intAt(i32, o, "q"));
    try testing.expectEqual(@as(?i32, std.math.minInt(i32)), intAt(i32, o, "n"));
    try testing.expectEqual(@as(?i32, 2), intAt(i32, o, "f"));
    try testing.expectEqual(@as(?i32, std.math.minInt(i32)), intAt(i32, o, "i"));
    try testing.expectEqual(@as(?i32, null), intAt(i32, o, "s"));
    try testing.expectEqual(@as(i64, std.math.maxInt(i64)), clamped(i64, 1e300));
    try testing.expectEqual(@as(u32, 0), clamped(u32, -4));
    try testing.expectEqual(@as(i32, 0), clamped(i32, std.math.nan(f64)));
    try testing.expectEqual(@as(?i64, null), whole(.{ .float = 1.5 }));
    try testing.expectEqual(@as(?i64, null), whole(.{ .float = 1e300 }));
    try testing.expectEqual(@as(?i64, 3), whole(.{ .float = 3 }));
    try testing.expectEqualStrings("7", str(o, "s").?);
    try testing.expectEqual(@as(f64, 2.9), num(o, "f", 0));
    try testing.expectEqual(@as(f64, 0), num(o, "s", 0));
}

test "an integral number writes as a JSON integer, anything else as a float" {
    try testing.expectEqual(@as(i64, 4), number(4.0).integer);
    try testing.expectEqual(@as(f64, 0.5), number(0.5).float);
    try testing.expect(number(1e300) == .float);
    try testing.expect(number(std.math.inf(f64)) == .float);
}
