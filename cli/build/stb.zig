//! The stb decoder's build-time limit: `STBI_MAX_DIMENSIONS` from common/config/constants.json,
//! so stb refuses the same oversized image the CLI's own decode guard does.
const std = @import("std");

/// stb's STBI_MAX_DIMENSIONS as a define: common/config/constants.json LIMITS.imageMaxSide, the
/// cap media/decodeGuard.zig reads at compile time too.
pub fn imageMaxSideFlag(b: *std.Build) []const u8 {
    const rel = b.pathJoin(&.{ b.root.sub_path, "../common/config/constants.json" });
    const text = b.root.root_dir.handle.readFileAlloc(b.graph.io, rel, b.graph.arena, .limited(1 << 20)) catch
        @panic("cannot read ../common/config/constants.json");
    const needle = "\"imageMaxSide\": ";
    const at = (std.mem.indexOf(u8, text, needle) orelse @panic("constants.json: no LIMITS.imageMaxSide")) + needle.len;
    var end = at;
    while (end < text.len and std.ascii.isDigit(text[end])) end += 1;
    return b.fmt("-DSTBI_MAX_DIMENSIONS={s}", .{text[at..end]});
}
