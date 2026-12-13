//! A session edit that runs out of memory part-way frees what it took exactly once: every
//! allocation in the edit is failed in turn under the leak-checking allocator. The view rebuild
//! is best-effort and swallows its own failures, so checkAllAllocationFailures cannot drive it.
const std = @import("std");
const Session = @import("../../src/console/session.zig").Session;
const picture = @import("../../src/console/llm/picture.zig");
const image = @import("../../src/media/image.zig");
const logo = @import("../../src/app/logo.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

fn filterTwice(a: std.mem.Allocator) !void {
    var session: Session = .{ .gpa = a };
    defer session.deinit();
    const px = try a.alloc(u8, 2 * 2 * 4);
    @memset(px, 9);
    try session.loadImage(.{ .width = 2, .height = 2, .pixels = px }, "oom", true, .png, null);
    try session.setFilter("sepia", "");
    try session.setFilter("custom", "#7c3aed");
}

test "setFilter: an allocation failing anywhere in it frees each string once" {
    var i: usize = 0;
    while (true) : (i += 1) {
        var failing = std.testing.FailingAllocator.init(testing.allocator, .{ .fail_index = i });
        filterTwice(failing.allocator()) catch |e| {
            try testing.expectEqual(error.OutOfMemory, e);
            continue;
        };
        if (!failing.has_induced_failure) break;
    }
}

fn openHeldPicture(a: std.mem.Allocator, png: []const u8) !void {
    var session: Session = .{ .gpa = a };
    defer session.deinit();
    const px = try a.alloc(u8, 2 * 2 * 4);
    @memset(px, 9);
    try session.loadImage(.{ .width = 2, .height = 2, .pixels = px }, "oom", true, .png, null);
    try session.setProjectPath("oom.stencil");
    {
        const path = try a.dupe(u8, "reply.png");
        errdefer a.free(path);
        const bytes = try a.dupe(u8, png);
        errdefer a.free(bytes);
        try session.reply_pictures.items.append(a, .{ .path = path, .bytes = bytes, .media_type = "image/png", .width = 2, .height = 2 });
    }
    try picture.doPicture(&session, testing.io, "open 1");
}

test "/picture open: an allocation failing anywhere in it frees the decoded picture and its source once" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var px: [2 * 2 * 4]u8 = @splat(200);
    const png = try image.encode(a, .{ .width = 2, .height = 2, .pixels = &px }, .png);
    defer a.free(png);
    var i: usize = 0;
    while (true) : (i += 1) {
        var failing = std.testing.FailingAllocator.init(a, .{ .fail_index = i });
        openHeldPicture(failing.allocator(), png) catch |e| {
            try testing.expectEqual(error.OutOfMemory, e);
            continue;
        };
        if (!failing.has_induced_failure) break;
    }
}
