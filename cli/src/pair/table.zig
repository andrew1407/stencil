//! common/config/pair.json read at compile time, so the cli paces on the table itself and a key it
//! lacks fails the build. The table's flat sections only; a pattern or a list stays in config.zig.
const std = @import("std");

const json = @embedFile("pair.json");

/// The text of `"section": { … }` up to its first `}` outside a string (a pattern holds braces).
fn span(comptime section: []const u8) []const u8 {
    @setEvalBranchQuota(json.len * 40);
    const needle = "\"" ++ section ++ "\": {";
    const at = (std.mem.indexOf(u8, json, needle) orelse @compileError("pair.json: no " ++ section)) + needle.len;
    var quoted = false;
    for (json[at..], at..) |c, i| {
        if (c == '"' and json[i - 1] != '\\') quoted = !quoted;
        if (c == '}' and !quoted) return json[at..i];
    }
    @compileError("pair.json: " ++ section);
}

fn after(comptime section: ?[]const u8, comptime key: []const u8) []const u8 {
    @setEvalBranchQuota(json.len * 40);
    const body = if (section) |s| span(s) else json;
    const needle = "\"" ++ key ++ "\": ";
    const at = std.mem.indexOf(u8, body, needle) orelse @compileError("pair.json: no " ++ key);
    return body[at + needle.len ..];
}

/// The whole number at `section.key` (`null`: the top level).
pub fn int(comptime section: ?[]const u8, comptime key: []const u8) comptime_int {
    comptime {
        const rest = after(section, key);
        var n: usize = 0;
        while (n < rest.len and std.ascii.isDigit(rest[n])) n += 1;
        return std.fmt.parseInt(u64, rest[0..n], 10) catch @compileError("pair.json: " ++ key ++ " is no number");
    }
}

/// The string at `section.key`, with no escapes in it.
pub fn str(comptime section: []const u8, comptime key: []const u8) [:0]const u8 {
    comptime {
        const rest = after(section, key);
        if (rest.len == 0 or rest[0] != '"') @compileError("pair.json: " ++ key ++ " is no string");
        const end = std.mem.indexOfScalarPos(u8, rest, 1, '"') orelse @compileError("pair.json: " ++ key);
        const out = rest[1..end];
        if (std.mem.indexOfScalar(u8, out, '\\') != null) @compileError("pair.json: " ++ key ++ " holds an escape");
        return std.fmt.comptimePrint("{s}", .{out});
    }
}
