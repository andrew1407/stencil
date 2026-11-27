//! `--version`: the about block every Stencil app shows — this CLI's version (build.zig.zon's
//! `.version`, handed in as a build option), then the ecosystem and the source repository from
//! the shared common/config/about.json. Scripts read the first line, `stencil <version>`.
const std = @import("std");
const build_options = @import("build_options");

const about_json = @embedFile("about.json");

pub const version: []const u8 = build_options.version;
pub const ecosystem = stringOf("ecosystem");
pub const repository = stringOf("repository");

/// The whole block, two lines, each newline-terminated.
pub const text = "stencil " ++ version ++ "\n" ++ ecosystem ++ " · " ++ repository ++ "\n";

/// The string value of the top-level about.json `key`. Comptime-only, so a missing key fails the build.
fn stringOf(comptime key: []const u8) []const u8 {
    @setEvalBranchQuota(about_json.len * 4);
    const needle = "\"" ++ key ++ "\": \"";
    const at = (std.mem.indexOf(u8, about_json, needle) orelse @compileError("about.json: no " ++ key)) + needle.len;
    const end = std.mem.indexOfScalarPos(u8, about_json, at, '"') orelse @compileError("about.json: bad " ++ key);
    return about_json[at..end];
}

/// Write the block to `out`.
pub fn write(out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.writeAll(text);
    try out.flush();
}

/// Print the block on stdout, the channel scripts read it from.
pub fn print(io: std.Io) std.Io.Writer.Error!void {
    var buf: [256]u8 = undefined;
    var stdout = std.Io.File.stdout().writerStreaming(io, &buf);
    try write(&stdout.interface);
}
