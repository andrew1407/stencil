//! common/config/constants.json read at compile time: the caps the cli shares with every other
//! surface (fetch and feed bytes, list pages, image sides, launch lengths), so a key the table
//! lacks fails the build instead of a literal drifting from it.
const std = @import("std");

const json = @embedFile("constants.json");

/// The whole number at `section.key`, the section a flat `{ … }` (no nested object before the key).
pub fn int(comptime section: []const u8, comptime key: []const u8) comptime_int {
    comptime {
        @setEvalBranchQuota(json.len * 40);
        const head = "\"" ++ section ++ "\": {";
        const at = (std.mem.indexOf(u8, json, head) orelse @compileError("constants.json: no " ++ section)) + head.len;
        const body = json[at..][0 .. std.mem.indexOfScalar(u8, json[at..], '}') orelse @compileError("constants.json: " ++ section)];
        const needle = "\"" ++ key ++ "\": ";
        const k = (std.mem.indexOf(u8, body, needle) orelse @compileError("constants.json: no " ++ section ++ "." ++ key)) + needle.len;
        var n: usize = 0;
        while (k + n < body.len and std.ascii.isDigit(body[k + n])) n += 1;
        return std.fmt.parseInt(u64, body[k..][0..n], 10) catch @compileError("constants.json: " ++ section ++ "." ++ key ++ " is no number");
    }
}

test "the compile-time scan reads what a JSON parser reads" {
    const doc = try std.json.parseFromSlice(std.json.Value, std.testing.allocator, json, .{});
    defer doc.deinit();
    const at = struct {
        fn f(d: std.json.Value, s: []const u8, k: []const u8) i64 {
            return d.object.get(s).?.object.get(k).?.integer;
        }
    }.f;
    try std.testing.expectEqual(at(doc.value, "NETWORK", "fetchBodyMaxBytes"), int("NETWORK", "fetchBodyMaxBytes"));
    try std.testing.expectEqual(at(doc.value, "NETWORK", "feedFrameMaxBytes"), int("NETWORK", "feedFrameMaxBytes"));
    try std.testing.expectEqual(at(doc.value, "LIMITS", "imageMaxSide"), int("LIMITS", "imageMaxSide"));
    try std.testing.expectEqual(at(doc.value, "LAUNCH", "openerMaxBytes"), int("LAUNCH", "openerMaxBytes"));
}
