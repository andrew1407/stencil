//! What reaches a pairing from other threads: a link's message, its end or its drained buffer,
//! a WebRTC hand-over's progress, and a wake. Any thread may push; only the pump drains, and
//! nothing here calls back, so libdatachannel's threads never wait on the pairing's own lock.
const std = @import("std");
const config = @import("../config.zig");

pub const Kind = enum { message, text, closed, drained, gathered, open, failed, channel, wake };

pub const Event = struct {
    id: u32,
    kind: Kind,
    /// A message's bytes, owned by the inbox's allocator.
    bytes: []u8 = &.{},
    dc: i32 = -1,
    code: config.Close = .linkLost,
    /// A loopback end's message: the host's own editor, never the link the byte cap closes.
    own: bool = false,
};

const Tally = struct { id: u32, bytes: usize };

/// Pairings one process holds at once; a link id's top byte names its pairing's slot.
pub const max_slots = 4;
var slots: [max_slots]std.atomic.Value(?*Inbox) = @splat(.init(null));

/// Claims a slot for `inbox`, the top byte of every id it routes; null when all are taken.
pub fn register(inbox: *Inbox) ?u8 {
    for (&slots, 0..) |*s, i| if (s.cmpxchgStrong(null, inbox, .acq_rel, .acquire) == null) return @intCast(i);
    return null;
}

pub fn unregister(slot: u8) void {
    slots[slot].store(null, .release);
}

/// The inbox a link id belongs to, for a callback on a library thread.
pub fn route(id: u32) ?*Inbox {
    const slot = id >> 24;
    return if (slot < max_slots) slots[slot].load(.acquire) else null;
}

/// Bytes queued and not yet drained past which a link is closed rather than buffered further:
/// `caps.maxGuestBytes`, what every guest's unfinished requests may hold together once drained (§4).
pub const max_queued_bytes: usize = (config.Caps{}).maxGuestBytes;

pub const Inbox = struct {
    gpa: std.mem.Allocator,
    io: std.Io,
    mutex: std.Io.Mutex = .init,
    cond: std.Io.Condition = .init,
    queue: std.ArrayList(Event) = .empty,
    queued_bytes: usize = 0,
    cap: usize = max_queued_bytes,
    /// Each link's queued bytes since the last drain, its own loopback's left out.
    tally: std.ArrayList(Tally) = .empty,

    pub fn deinit(self: *Inbox) void {
        for (self.queue.items) |e| self.gpa.free(e.bytes);
        self.queue.deinit(self.gpa);
        self.tally.deinit(self.gpa);
    }

    /// Queues `ev` (its bytes taken). Past the byte cap the link queuing most is closed until it fits;
    /// out of memory, `ev`'s link instead.
    pub fn push(self: *Inbox, ev: Event) void {
        self.mutex.lockUncancelable(self.io);
        defer self.mutex.unlock(self.io);
        var e = ev;
        while (e.bytes.len != 0 and self.queued_bytes + e.bytes.len > self.cap) {
            const victim = self.largest(e) orelse e.id;
            if (victim == e.id) {
                self.gpa.free(e.bytes);
                e = .{ .id = ev.id, .kind = .closed };
            } else self.evict(victim);
        }
        if (e.bytes.len != 0 and !e.own) self.count(e.id, e.bytes.len) catch {
            self.gpa.free(e.bytes);
            e = .{ .id = ev.id, .kind = .closed };
        };
        self.queue.append(self.gpa, e) catch {
            self.gpa.free(e.bytes);
            e = .{ .id = ev.id, .kind = .closed };
            self.queue.append(self.gpa, e) catch return;
        };
        self.queued_bytes += e.bytes.len;
        self.cond.signal(self.io);
    }

    fn count(self: *Inbox, id: u32, n: usize) !void {
        for (self.tally.items) |*t| if (t.id == id) {
            t.bytes += n;
            return;
        };
        try self.tally.append(self.gpa, .{ .id = id, .bytes = n });
    }

    /// The link holding most queued bytes with `e` counted, never a loopback's; null when none does.
    fn largest(self: *const Inbox, e: Event) ?u32 {
        var best: ?Tally = if (e.own) null else .{ .id = e.id, .bytes = e.bytes.len };
        for (self.tally.items) |t| {
            const n = t.bytes + if (t.id == e.id and !e.own) e.bytes.len else 0;
            if (best == null or n > best.?.bytes) best = .{ .id = t.id, .bytes = n };
        }
        return if (best) |b| b.id else null;
    }

    /// Drops link `id`'s queued messages and queues its end in their place.
    fn evict(self: *Inbox, id: u32) void {
        var kept: usize = 0;
        for (self.queue.items) |q| {
            if (q.id == id and q.kind == .message and !q.own) {
                self.queued_bytes -= q.bytes.len;
                self.gpa.free(q.bytes);
            } else {
                self.queue.items[kept] = q;
                kept += 1;
            }
        }
        self.queue.shrinkRetainingCapacity(kept);
        self.queue.appendAssumeCapacity(.{ .id = id, .kind = .closed }); // a message was just dropped
        for (self.tally.items, 0..) |t, i| if (t.id == id) {
            _ = self.tally.swapRemove(i);
            break;
        };
    }

    /// A copy of `bytes` as a message for link `id`; `own` for a loopback end's.
    pub fn pushMessage(self: *Inbox, id: u32, bytes: []const u8, own: bool) void {
        const copy = self.gpa.dupe(u8, bytes) catch return self.push(.{ .id = id, .kind = .closed });
        self.push(.{ .id = id, .kind = .message, .bytes = copy, .own = own });
    }

    /// Waits until something is queued or `timeout_ms` passes, then hands every event to `out`.
    pub fn drain(self: *Inbox, out: *std.ArrayList(Event), timeout_ms: i64) void {
        self.mutex.lockUncancelable(self.io);
        defer self.mutex.unlock(self.io);
        if (self.queue.items.len == 0 and timeout_ms > 0) {
            self.cond.waitTimeout(self.io, &self.mutex, .{ .duration = .{ .raw = .fromMilliseconds(timeout_ms), .clock = .awake } }) catch {};
        }
        out.appendSlice(self.gpa, self.queue.items) catch return;
        self.queue.clearRetainingCapacity();
        self.queued_bytes = 0;
        self.tally.clearRetainingCapacity();
    }
};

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
