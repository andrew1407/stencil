//! A link's outbox (contracts/pair/pair-contract.md §3): one queue per lane — a request or response
//! stream with its cancel, else the shared lane 0 — and the turn order of the waiting lanes, so a
//! lane's next frame is found without walking the messages queued ahead of it. Browser twin: endpoint.js.
const std = @import("std");
const config = @import("../config.zig");
const Blob = @import("../wire/blob.zig").Blob;

/// `front` (owned, often empty) goes on the wire before `bytes`, so a response's body is never joined to its head.
pub const Out = struct { type: config.FrameType, stream: u32, front: []u8 = &.{}, bytes: []u8, blob: ?*Blob = null, at: usize = 0, cancelled: bool = false };

/// A message's lane (§3): its stream for a request, its cancel and a response; 0, shared, for the rest.
pub fn laneOf(t: config.FrameType, stream: u32) u32 {
    return if (t == .request or t == .response or t == .cancel) stream else 0;
}

/// A hello carries its invite's secret (§5): wiped before its bytes go back.
pub fn freeOut(gpa: std.mem.Allocator, o: Out) void {
    if (o.type == .hello) for ([_][]u8{ o.front, o.bytes }) |b| std.crypto.secureZero(u8, b);
    gpa.free(o.front);
    if (o.blob) |b| b.release(gpa) else gpa.free(o.bytes);
}

pub const Outbox = struct {
    /// Each lane's messages, oldest first; a stream's lane goes once it is empty, the shared one stays.
    lanes: std.AutoArrayHashMapUnmanaged(u32, std.ArrayList(Out)) = .empty,
    /// The waiting lanes, the next to put a frame on the link first.
    turns: std.ArrayList(u32) = .empty,
    /// Messages queued across every lane.
    count: usize = 0,

    pub fn deinit(self: *Outbox, gpa: std.mem.Allocator) void {
        self.clear(gpa);
        self.lanes.deinit(gpa);
        self.turns.deinit(gpa);
    }

    /// Frees every queued message and forgets every lane.
    pub fn clear(self: *Outbox, gpa: std.mem.Allocator) void {
        for (self.lanes.values()) |*q| {
            for (q.items) |o| freeOut(gpa, o);
            q.deinit(gpa);
        }
        self.lanes.clearRetainingCapacity();
        self.turns.clearRetainingCapacity();
        self.count = 0;
    }

    /// Queues `out` behind its lane's; false, nothing taken, when memory runs out.
    pub fn push(self: *Outbox, gpa: std.mem.Allocator, out: Out) bool {
        const lane = laneOf(out.type, out.stream);
        self.turns.ensureUnusedCapacity(gpa, 1) catch return false;
        const slot = self.lanes.getOrPut(gpa, lane) catch return false;
        if (!slot.found_existing) slot.value_ptr.* = .empty;
        slot.value_ptr.append(gpa, out) catch {
            if (!slot.found_existing) _ = self.lanes.swapRemove(lane);
            return false;
        };
        if (slot.value_ptr.items.len == 1) self.turns.appendAssumeCapacity(lane);
        self.count += 1;
        return true;
    }

    /// The oldest message of `lane`, null when none waits.
    pub fn headOf(self: *Outbox, lane: u32) ?*Out {
        const q = self.lanes.getPtr(lane) orelse return null;
        return if (q.items.len == 0) null else &q.items[0];
    }

    /// The lane whose turn it is, out of the turn order until `took` puts it back; null when none waits.
    pub fn nextTurn(self: *Outbox) ?u32 {
        return if (self.turns.items.len == 0) null else self.turns.orderedRemove(0);
    }

    /// `lane` put a frame on the link: its head leaves when `done`, returned for the caller to free,
    /// and the lane takes its next turn while anything is left in it.
    pub fn took(self: *Outbox, gpa: std.mem.Allocator, lane: u32, done: bool) ?Out {
        const q = self.lanes.getPtr(lane) orelse return null;
        const out: ?Out = if (done) q.orderedRemove(0) else null;
        self.count -= @intFromBool(done);
        if (q.items.len != 0) {
            self.turns.appendAssumeCapacity(lane);
        } else if (lane != 0) {
            q.deinit(gpa);
            _ = self.lanes.swapRemove(lane);
        }
        return out;
    }

    /// Whether a `t` message waits on the shared lane (a ping or a pong).
    pub fn waits(self: *Outbox, t: config.FrameType) bool {
        const q = self.lanes.getPtr(0) orelse return false;
        for (q.items) |o| if (o.type == t) return true;
        return false;
    }

    /// Response streams whose last frame has not yet left.
    pub fn responses(self: *const Outbox) usize {
        var n: usize = 0;
        for (self.lanes.values()) |q| for (q.items) |o| {
            n += @intFromBool(o.type == .response);
        };
        return n;
    }

    /// Marks `stream`'s queued response cancelled; returns the bytes it no longer owes.
    pub fn dropResponse(self: *Outbox, stream: u32) usize {
        const q = self.lanes.getPtr(stream) orelse return 0;
        var n: usize = 0;
        for (q.items) |*o| if (o.type == .response and o.stream == stream and !o.cancelled) {
            n += o.front.len + o.bytes.len - o.at;
            o.cancelled = true;
        };
        return n;
    }
};

test "each lane keeps its order and the waiting lanes take turns; an emptied stream lane is forgotten" {
    const a = std.testing.allocator;
    var box: Outbox = .{};
    defer box.deinit(a);
    for ([_]struct { config.FrameType, u32 }{ .{ .response, 1 }, .{ .event, 0 }, .{ .response, 1 }, .{ .response, 3 } }) |m|
        try std.testing.expect(box.push(a, .{ .type = m[0], .stream = m[1], .bytes = try a.dupe(u8, "x") }));
    try std.testing.expectEqual(@as(usize, 4), box.count);
    try std.testing.expectEqual(@as(usize, 3), box.responses());
    var order: [4]u32 = undefined;
    for (&order) |*lane| {
        lane.* = box.nextTurn().?;
        freeOut(a, box.took(a, lane.*, true).?);
    }
    try std.testing.expectEqualSlices(u32, &.{ 1, 0, 3, 1 }, &order);
    try std.testing.expect(box.nextTurn() == null and box.count == 0);
    try std.testing.expectEqual(@as(usize, 1), box.lanes.count()); // the shared lane stays
}
