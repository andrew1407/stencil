//! The pairing corpora's matching rules (common/fixtures/pair/_schema.md): a partial or an exact
//! JSON match with the `$absent`, `$string`, `$number` and `$token` words, hex, and a case's `caps`.
const std = @import("std");
const config = @import("../../src/pair/config.zig");

const Value = std.json.Value;

fn isNumber(v: Value) bool {
    return v == .integer or v == .float or v == .number_string;
}

fn numberOf(v: Value) ?f64 {
    return switch (v) {
        .integer => |i| @floatFromInt(i),
        .float => |f| f,
        .number_string => |s| std.fmt.parseFloat(f64, s) catch null,
        else => null,
    };
}

/// Whether `got` matches `want`: every key `want` names (all of them, and no others, when `exact`).
pub fn matches(want: Value, got: ?Value, exact: bool) bool {
    if (want == .string) {
        const w = want.string;
        if (std.mem.eql(u8, w, "$absent")) return got == null;
        if (std.mem.eql(u8, w, "$string")) return got != null and got.? == .string;
        if (std.mem.eql(u8, w, "$number")) return got != null and isNumber(got.?);
        if (std.mem.eql(u8, w, "$token")) return got != null and got.? == .string and std.mem.startsWith(u8, got.?.string, config.token_prefix);
    }
    const g = got orelse return false;
    switch (want) {
        .object => |wo| {
            if (g != .object) return false;
            var it = wo.iterator();
            var named: usize = 0;
            while (it.next()) |kv| {
                if (!matches(kv.value_ptr.*, g.object.get(kv.key_ptr.*), exact)) return false;
                named += 1;
            }
            return !exact or named == g.object.count();
        },
        .array => |wa| {
            if (g != .array or g.array.items.len != wa.items.len) return false;
            for (wa.items, g.array.items) |w, x| if (!matches(w, x, exact)) return false;
            return true;
        },
        .string => |s| return g == .string and std.mem.eql(u8, s, g.string),
        .bool => |b| return g == .bool and g.bool == b,
        .null => return g == .null,
        else => return numberOf(g) != null and numberOf(want).? == numberOf(g).?,
    }
}

pub fn hex(a: std.mem.Allocator, text: []const u8) ![]u8 {
    const out = try a.alloc(u8, text.len / 2);
    return std.fmt.hexToBytes(out, text);
}

/// The default caps with a case's `caps` object laid over them.
pub fn capsOf(v: ?Value) config.Caps {
    var caps: config.Caps = .{};
    const o = v orelse return caps;
    if (o != .object) return caps;
    inline for (@typeInfo(config.Caps).@"struct".field_names) |f| if (o.object.get(f)) |n| {
        @field(caps, f) = @intCast(n.integer);
    };
    return caps;
}

/// The stream ids of an optional array.
pub fn streams(a: std.mem.Allocator, v: ?Value) ![]u32 {
    const arr = v orelse return &.{};
    const out = try a.alloc(u32, arr.array.items.len);
    for (arr.array.items, out) |x, *o| o.* = @intCast(x.integer);
    return out;
}
