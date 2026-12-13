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
/// Callbacks between `route` and `Lease.release` per slot; `unregister` waits for zero.
var readers: [max_slots]std.atomic.Value(u32) = @splat(.init(0));

/// Claims a slot for `inbox`, the top byte of every id it routes; null when all are taken.
pub fn register(inbox: *Inbox) ?u8 {
    for (&slots, 0..) |*s, i| if (s.cmpxchgStrong(null, inbox, .acq_rel, .acquire) == null) return @intCast(i);
    return null;
}

/// Frees the slot once no callback still holds its inbox, so the inbox may be destroyed after.
pub fn unregister(slot: u8) void {
    slots[slot].store(null, .seq_cst);
    while (readers[slot].load(.seq_cst) != 0) std.Thread.yield() catch {};
}

/// A callback's hold on its pairing's inbox: the slot is not freed until it is released.
pub const Lease = struct {
    inbox: *Inbox,
    slot: u8,

    pub fn release(self: Lease) void {
        _ = readers[self.slot].fetchSub(1, .seq_cst);
    }
};

/// The inbox a link id belongs to, for a callback on a library thread; release the lease after the push.
pub fn route(id: u32) ?Lease {
    const slot = id >> 24;
    if (slot >= max_slots) return null;
    _ = readers[slot].fetchAdd(1, .seq_cst);
    const inbox = slots[slot].load(.seq_cst) orelse {
        _ = readers[slot].fetchSub(1, .seq_cst);
        return null;
    };
    return .{ .inbox = inbox, .slot = @intCast(slot) };
}

/// Callbacks holding slot `slot` now.
pub fn holding(slot: u8) u32 {
    return readers[slot].load(.seq_cst);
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
