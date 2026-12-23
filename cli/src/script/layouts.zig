//! The layout documents one `--script` run reads, each once: apply.zig draws them, and an
//! `@undo` replay or the next input of a glob finds them here.
const std = @import("std");

const layout_mod = @import("../media/layout.zig");
const pipeline = @import("../pipeline.zig");

/// The run's parsed layout documents by source, so an @undo replay or the next input of a glob
/// reads a layout from here instead of fetching it again. Keys borrow the script's strings.
pub const Layouts = struct {
    docs: std.StringHashMapUnmanaged(layout_mod.Layout) = .empty,

    pub fn deinit(self: *Layouts, gpa: std.mem.Allocator) void {
        var it = self.docs.valueIterator();
        while (it.next()) |doc| doc.deinit();
        self.docs.deinit(gpa);
    }

    /// Valid until the next `get`: a new entry may move the table.
    pub fn get(self: *Layouts, gpa: std.mem.Allocator, io: std.Io, src: []const u8) !*const layout_mod.Layout {
        const slot = try self.docs.getOrPut(gpa, src);
        if (slot.found_existing) return slot.value_ptr;
        slot.value_ptr.* = pipeline.loadLayoutDoc(gpa, io, src) catch |e| {
            _ = self.docs.remove(src);
            return e;
        };
        return slot.value_ptr;
    }
};

test "a layout is read once per run: a replay finds it even after the file is gone" {
    const gpa = std.testing.allocator;
    var threaded = std.Io.Threaded.init(gpa, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const doc = "stencil_apply_cached_layout.json";
    try std.Io.Dir.cwd().writeFile(io, .{ .sub_path = doc, .data = "{\"lines\":[]}" });
    var layouts: Layouts = .{};
    defer layouts.deinit(gpa);
    _ = try layouts.get(gpa, io, doc);
    try std.Io.Dir.cwd().deleteFile(io, doc);
    _ = try layouts.get(gpa, io, doc);
    try std.testing.expectEqual(@as(u32, 1), layouts.docs.count());
}
