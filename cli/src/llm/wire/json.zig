//! The two std.json member lookups the wire layer and the transport share.
const std = @import("std");
const json = @import("../../json/value.zig");

pub const member = json.member;

/// The named member when it is a string, or null.
pub fn memberStr(v: std.json.Value, key: []const u8) ?[]const u8 {
    const m = member(v, key) orelse return null;
    return if (m == .string) m.string else null;
}
