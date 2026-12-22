//! The orientation flags after the crop: `--flip`, `-r`/`--rotate` quarter turns, and `--tilt
//! <degrees>` with `--tilt-at <x>,<y>` (CONTRACT.md §1). Tilt degrees are clockwise, in [-360, 360],
//! fractions allowed; its pivot is a pixel of the rotated picture, its centre when absent.
const std = @import("std");
const logo = @import("../app/logo.zig");
const testing = std.testing;
const options = @import("options.zig");
const state = @import("state.zig");
const parser = @import("parse.zig");

const Error = options.Error;
const Options = options.Options;
const ParseState = state.ParseState;
const eq = state.eq;

/// opRegistry.json's tilt `degrees` range.
pub const max_degrees: f64 = 360;

/// Consume `arg` when it is an orientation flag; false leaves it to the caller.
pub fn flag(opts: *Options, arg: []const u8, st: *ParseState) Error!bool {
    if (eq(arg, "--flip")) {
        opts.flip = true;
    } else if (eq(arg, "-r") or eq(arg, "--rotate")) {
        opts.rotate = try state.parseI32("--rotate", try state.value(st, "--rotate"));
    } else if (eq(arg, "--tilt")) {
        opts.tilt = try degrees(try state.value(st, "--tilt"));
    } else if (eq(arg, "--tilt-at")) {
        opts.tilt_at = try pivot(try state.value(st, "--tilt-at"));
    } else return false;
    return true;
}

/// A pivot without an angle would be dropped silently.
pub fn finish(opts: Options) Error!void {
    if (opts.tilt_at != null and opts.tilt == null) {
        logo.err("--tilt-at needs --tilt\n", .{});
        return Error.BadValue;
    }
}

pub fn degrees(v: []const u8) Error!f64 {
    if (number(v)) |d| if (@abs(d) <= max_degrees) return d;
    logo.err("--tilt expects degrees in [-360, 360], got '{s}'\n", .{v});
    return Error.BadNumber;
}

pub fn pivot(v: []const u8) Error![2]f64 {
    const comma = std.mem.indexOfScalar(u8, v, ',');
    if (comma) |i| if (number(v[0..i])) |x| if (number(v[i + 1 ..])) |y| return .{ x, y };
    logo.err("--tilt-at expects <x>,<y> in pixels, got '{s}'\n", .{v});
    return Error.BadValue;
}

// A finite decimal; Zig's parseFloat also reads "inf", "nan" and hex, which no caller means.
pub fn number(s: []const u8) ?f64 {
    const t = std.mem.trim(u8, s, " ");
    if (t.len == 0) return null;
    for (t) |ch| if (!(std.ascii.isDigit(ch) or ch == '.' or ch == '-' or ch == '+' or ch == 'e' or ch == 'E')) return null;
    const d = std.fmt.parseFloat(f64, t) catch return null;
    return if (std.math.isFinite(d)) d else null;
}

test "parse: --tilt takes a fraction in [-360, 360]; --tilt-at a pixel pair beside it" {
    const on = [_][:0]const u8{ "-i", "in.png", "-r", "1", "--tilt", "7.5", "--tilt-at", "120,80", "out.png" };
    const o = try parser.parse(&on);
    try testing.expectEqual(@as(?f64, 7.5), o.tilt);
    try testing.expectEqual(@as(f64, 120), o.tilt_at.?[0]);
    try testing.expectEqual(@as(f64, 80), o.tilt_at.?[1]);
    const neg = [_][:0]const u8{ "-i", "in.png", "--tilt", "-360", "out.png" };
    try testing.expectEqual(@as(?f64, -360), (try parser.parse(&neg)).tilt);
    const off = [_][:0]const u8{ "-i", "in.png", "out.png" };
    try testing.expectEqual(@as(?f64, null), (try parser.parse(&off)).tilt);
}

test "parse: a tilt out of range, not a number, or a pivot alone is refused" {
    for ([_][]const u8{ "360.5", "-1000", "x", "", "nan", "inf", "0x10" }) |bad| {
        try testing.expectError(Error.BadNumber, degrees(bad));
    }
    for ([_][]const u8{ "120", "120,", ",80", "a,b", "1,2,3" }) |bad| {
        try testing.expectError(Error.BadValue, pivot(bad));
    }
    const alone = [_][:0]const u8{ "-i", "in.png", "--tilt-at", "1,2", "out.png" };
    try testing.expectError(Error.BadValue, parser.parse(&alone));
    const bare = [_][:0]const u8{ "-i", "in.png", "--tilt" };
    try testing.expectError(Error.MissingValue, parser.parse(&bare));
}
