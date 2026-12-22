// The pairing inbox (contracts/pair/pair-contract.md §4): events handed over in order, the byte cap
// closing the link queuing most, a message the queue could not take heard as its link's end, and a
// slot that is not freed while a library callback still holds its inbox.
const std = @import("std");
const inboxMod = @import("../../src/pair/link/inbox.zig");
const Inbox = inboxMod.Inbox;
const Event = inboxMod.Event;
const Kind = inboxMod.Kind;

test "an inbox hands its events over in order and frees what it still holds" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var inbox = Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    inbox.pushMessage(1, "ab", false);
    inbox.push(.{ .id = 2, .kind = .wake });
    var out: std.ArrayList(Event) = .empty;
    defer out.deinit(a);
    inbox.drain(&out, 0);
    try std.testing.expectEqual(@as(usize, 2), out.items.len);
    try std.testing.expectEqualStrings("ab", out.items[0].bytes);
    a.free(out.items[0].bytes);
    inbox.pushMessage(3, "kept", false);
}

test "past the byte cap the link queuing most is closed, never the own loopback, not the next to push" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var inbox = Inbox{ .gpa = a, .io = threaded.io(), .cap = 12 };
    defer inbox.deinit();
    inbox.pushMessage(9, "loopback", true);
    inbox.pushMessage(2, "bbb", false);
    inbox.pushMessage(1, "aa", false); // over: guest 2 queued more than guest 1, so it ends
    inbox.pushMessage(9, "own!", true); // over again: guest 1 ends, the own link never
    var out: std.ArrayList(Event) = .empty;
    defer out.deinit(a);
    inbox.drain(&out, 0);
    defer for (out.items) |e| a.free(e.bytes);
    const want = [_]struct { u32, Kind }{ .{ 9, .message }, .{ 2, .closed }, .{ 1, .closed }, .{ 9, .message } };
    try std.testing.expectEqual(want.len, out.items.len);
    for (want, out.items) |w, e| try std.testing.expect(w[0] == e.id and w[1] == e.kind);
}

/// The backing allocator with its next allocation refused once `armed`.
const FailOnce = struct {
    inner: std.mem.Allocator,
    armed: bool = false,

    fn alloc(ctx: *anyopaque, len: usize, alignment: std.mem.Alignment, ra: usize) ?[*]u8 {
        const self: *FailOnce = @ptrCast(@alignCast(ctx));
        if (self.armed) {
            self.armed = false;
            return null;
        }
        return self.inner.rawAlloc(len, alignment, ra);
    }
    fn resize(ctx: *anyopaque, memory: []u8, alignment: std.mem.Alignment, new_len: usize, ra: usize) bool {
        const self: *FailOnce = @ptrCast(@alignCast(ctx));
        return self.inner.rawResize(memory, alignment, new_len, ra);
    }
    fn remap(ctx: *anyopaque, memory: []u8, alignment: std.mem.Alignment, new_len: usize, ra: usize) ?[*]u8 {
        const self: *FailOnce = @ptrCast(@alignCast(ctx));
        return self.inner.rawRemap(memory, alignment, new_len, ra);
    }
    fn free(ctx: *anyopaque, memory: []u8, alignment: std.mem.Alignment, ra: usize) void {
        const self: *FailOnce = @ptrCast(@alignCast(ctx));
        self.inner.rawFree(memory, alignment, ra);
    }
};

test "a message the queue could not take is freed, uncounted, and heard as the link's end" {
    var once = FailOnce{ .inner = std.testing.allocator };
    const a: std.mem.Allocator = .{ .ptr = &once, .vtable = &.{ .alloc = FailOnce.alloc, .resize = FailOnce.resize, .remap = FailOnce.remap, .free = FailOnce.free } };
    var threaded = std.Io.Threaded.init(std.testing.allocator, .{});
    defer threaded.deinit();
    var inbox = Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    const bytes = try a.dupe(u8, "ab");
    once.armed = true;
    inbox.push(.{ .id = 7, .kind = .message, .bytes = bytes });
    try std.testing.expectEqual(@as(usize, 0), inbox.queued_bytes);
    try std.testing.expectEqual(@as(usize, 1), inbox.queue.items.len);
    try std.testing.expectEqual(Kind.closed, inbox.queue.items[0].kind);
}

fn unregisterThenMark(slot: u8, done: *std.atomic.Value(bool)) void {
    inboxMod.unregister(slot);
    done.store(true, .release);
}

test "a slot is not freed while a callback past route still holds its inbox" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var inbox = Inbox{ .gpa = a, .io = io };
    defer inbox.deinit();
    const slot = inboxMod.register(&inbox) orelse return error.NoSlot;
    const id = (@as(u32, slot) << 24) | 1;
    const lease = inboxMod.route(id) orelse return error.NotRouted;
    try std.testing.expectEqual(@as(u32, 1), inboxMod.holding(slot));
    var done = std.atomic.Value(bool).init(false);
    const t = std.Thread.spawn(.{}, unregisterThenMark, .{ slot, &done }) catch |e| {
        lease.release();
        inboxMod.unregister(slot);
        return e;
    };
    var held = true;
    defer if (held) {
        lease.release();
        t.join();
    };
    // unregister has begun once the slot stops routing; from then on it waits for this lease
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (inboxMod.route(id)) |late| {
        late.release();
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 10_000) return error.Timeout;
        try io.sleep(.fromMilliseconds(1), .awake);
    }
    try std.testing.expect(!done.load(.acquire));
    lease.inbox.pushMessage(id, "late", false);
    held = false;
    lease.release();
    t.join();
    try std.testing.expect(done.load(.acquire));
    try std.testing.expectEqual(@as(u32, 0), inboxMod.holding(slot));
    var out: std.ArrayList(Event) = .empty;
    defer out.deinit(a);
    inbox.drain(&out, 0);
    defer for (out.items) |e| a.free(e.bytes);
    try std.testing.expectEqualStrings("late", out.items[0].bytes);
}
