//! One side of a link speaking frames (contracts/pair/pair-contract.md §2–§4): messages out, cut
//! to the link's chunk and held while its buffer is over `rtc.bufferedHighBytes`; messages in under
//! the caps; pings, the idle close and the parting bye. Browser twin: endpoint.js; desktop too.
const std = @import("std");
const config = @import("../config.zig");
const frame = @import("../wire/frame.zig");
const reassembler = @import("../wire/reassembler.zig");
const Link = @import("link.zig").Link;
const Blob = @import("../wire/blob.zig").Blob;

pub const Message = reassembler.Message;

/// What the endpoint tells its owner; `message` is the owner's to deinit.
pub const Owner = struct {
    ctx: ?*anyopaque = null,
    message: *const fn (ctx: ?*anyopaque, msg: *Message) void,
    closed: *const fn (ctx: ?*anyopaque, code: config.Close) void,
    /// A message's last frame (or the FIN that ended it) has left.
    sent: ?*const fn (ctx: ?*anyopaque, t: config.FrameType, stream: u32) void = null,
};

const none: []u8 = &.{};

/// `front` (owned, often empty) goes on the wire before `bytes`, so a response's body is never joined to its head.
const Out = struct { type: config.FrameType, stream: u32, front: []u8 = none, bytes: []u8, blob: ?*Blob = null, at: usize = 0, cancelled: bool = false };

/// A message's lane (§3): its stream for a request, its cancel and a response; 0, shared, for the rest.
fn laneOf(t: config.FrameType, stream: u32) u32 {
    return if (t == .request or t == .response or t == .cancel) stream else 0;
}

/// A hello carries its invite's secret (§5): wiped before its bytes go back.
fn freeOut(gpa: std.mem.Allocator, o: Out) void {
    if (o.type == .hello) for ([_][]u8{ o.front, o.bytes }) |b| std.crypto.secureZero(u8, b);
    gpa.free(o.front);
    if (o.blob) |b| b.release(gpa) else gpa.free(o.bytes);
}

pub const Endpoint = struct {
    gpa: std.mem.Allocator,
    link: Link,
    rx: reassembler.Reassembler,
    owner: Owner,
    timing: config.Timing = .{},
    outbox: std.ArrayList(Out) = .empty,
    /// The waiting lanes, the next to put a frame on the link first.
    turns: std.ArrayList(u32) = .empty,
    /// A frame left since the last tick; and the tick from which none has, null while nothing waits.
    took: bool = false,
    stalled_ms: ?i64 = null,
    /// Bytes queued and not yet on the link; past `max_waiting` (a host's link to a guest, §4) it ends `idle`.
    waiting: usize = 0,
    max_waiting: ?usize = null,
    last_rx_ms: i64,
    next_ping_ms: i64,
    closed: bool = false,
    close_code: config.Close = .linkLost,

    pub fn init(gpa: std.mem.Allocator, link: Link, role: reassembler.Role, caps: config.Caps, owner: Owner, now: i64) Endpoint {
        const t: config.Timing = .{};
        return .{ .gpa = gpa, .link = link, .rx = .{ .gpa = gpa, .role = role, .caps = caps }, .owner = owner, .last_rx_ms = now, .next_ping_ms = now + t.pingIntervalMs };
    }

    pub fn deinit(self: *Endpoint) void {
        for (self.outbox.items) |o| freeOut(self.gpa, o);
        self.outbox.deinit(self.gpa);
        self.turns.deinit(self.gpa);
        self.rx.deinit();
        self.link.ended(self.close_code);
    }

    pub fn receive(self: *Endpoint, bytes: []const u8, now: i64) void {
        if (self.closed) return;
        self.last_rx_ms = now;
        var msg = (self.rx.push(bytes) catch |e| return self.close(frame.closeFor(e))) orelse return;
        switch (msg.type) {
            .ping => if (!self.waits(.pong)) {
                _ = self.queue(.pong, 0, none);
            },
            .pong => {},
            .bye => {
                const code = config.closeOf(msg.str("code") orelse "leaving");
                msg.deinit(self.gpa);
                return self.linkEnded(code);
            },
            else => return self.owner.message(self.owner.ctx, &msg),
        }
        msg.deinit(self.gpa);
    }

    /// The idle close and the ping, once their times come; a peer that stopped reading is idle too.
    pub fn tick(self: *Endpoint, now: i64) void {
        if (self.closed) return;
        if (now - self.last_rx_ms > self.timing.idleTimeoutMs) return self.close(.idle);
        if (now >= self.next_ping_ms) {
            self.next_ping_ms = now + self.timing.pingIntervalMs;
            if (!self.waits(.ping)) _ = self.queue(.ping, 0, none);
        }
        self.flush();
        if (!self.closed and self.stalled(now)) self.close(.idle);
    }

    /// §4: frames waiting and none taken for `timing.idleTimeoutMs`, counted from the first tick that saw it.
    fn stalled(self: *Endpoint, now: i64) bool {
        const queued = self.outbox.items.len != 0;
        if (self.took or !queued) {
            self.took = false;
            self.stalled_ms = if (queued) now else null;
            return false;
        }
        const since = self.stalled_ms orelse now;
        self.stalled_ms = since;
        return now - since > self.timing.idleTimeoutMs;
    }

    fn waits(self: *const Endpoint, t: config.FrameType) bool {
        for (self.outbox.items) |o| if (o.type == t) return true;
        return false;
    }

    /// The oldest message of `lane` still in the outbox.
    fn head(self: *const Endpoint, lane: u32) ?usize {
        for (self.outbox.items, 0..) |o, i| if (laneOf(o.type, o.stream) == lane) return i;
        return null;
    }

    /// Queues one message (`bytes` taken); false once the endpoint has closed.
    pub fn queue(self: *Endpoint, t: config.FrameType, stream: u32, bytes: []u8) bool {
        return self.queueParts(t, stream, none, bytes, null);
    }

    /// Queues one message that is `front` then `bytes`, both taken; `bytes` are `blob`'s when it is set.
    pub fn queueParts(self: *Endpoint, t: config.FrameType, stream: u32, front: []u8, bytes: []u8, blob: ?*Blob) bool {
        const out = Out{ .type = t, .stream = stream, .front = front, .bytes = bytes, .blob = blob };
        if (self.closed or !self.reserve()) {
            freeOut(self.gpa, out);
            self.close(.linkLost);
            return false;
        }
        const lane = laneOf(t, stream);
        if (self.head(lane) == null) self.turns.appendAssumeCapacity(lane);
        self.outbox.appendAssumeCapacity(out);
        self.waiting += front.len + bytes.len;
        self.flush();
        if (self.max_waiting) |cap| if (self.waiting > cap) self.close(.idle);
        return !self.closed;
    }

    fn reserve(self: *Endpoint) bool {
        self.outbox.ensureUnusedCapacity(self.gpa, 1) catch return false;
        self.turns.ensureUnusedCapacity(self.gpa, 1) catch return false;
        return true;
    }

    pub fn queueCopy(self: *Endpoint, t: config.FrameType, stream: u32, bytes: []const u8) bool {
        return self.queue(t, stream, self.gpa.dupe(u8, bytes) catch return false);
    }

    /// Response streams whose last frame has not yet left.
    pub fn queuedResponses(self: *const Endpoint) usize {
        var n: usize = 0;
        for (self.outbox.items) |o| n += @intFromBool(o.type == .response);
        return n;
    }

    /// The guest cancelled `stream`: its response ends with one empty FIN instead of the rest.
    pub fn dropResponse(self: *Endpoint, stream: u32) void {
        for (self.outbox.items) |*o| if (o.type == .response and o.stream == stream and !o.cancelled) {
            self.waiting -= o.front.len + o.bytes.len - o.at;
            o.cancelled = true;
        };
    }

    /// A guest no longer wants `stream`'s answer: what arrives of it from here is dropped.
    pub fn cancel(self: *Endpoint, stream: u32) void {
        self.rx.forget(stream) catch {};
        _ = self.queue(.cancel, stream, none);
    }

    /// One frame of each waiting lane in turn (§3), while the link's buffer is under its high mark.
    pub fn flush(self: *Endpoint) void {
        var buf: [config.chunk_loopback]u8 = undefined;
        while (self.turns.items.len != 0 and !self.closed) {
            if (self.link.bufferedAmount() > config.buffered_high_bytes) return;
            const lane = self.turns.orderedRemove(0);
            const i = self.head(lane) orelse continue;
            const o = &self.outbox.items[i];
            if (o.cancelled) o.at = 0;
            const front: []const u8, const bytes: []const u8 = if (o.cancelled) .{ &.{}, &.{} } else .{ o.front, o.bytes };
            const f = frame.nextFrameOf(&buf, o.type, o.stream, front, bytes, &o.at, self.link.maxChunk());
            if (!self.link.sendWiped(f, o.type == .hello)) return self.close(.linkLost);
            self.took = true;
            self.waiting -= f.len - config.header_bytes;
            const done: ?Out = if (o.at < front.len + bytes.len) null else self.outbox.orderedRemove(i);
            if (self.head(lane) != null) self.turns.appendAssumeCapacity(lane);
            const sent = done orelse continue;
            freeOut(self.gpa, sent);
            if (self.owner.sent) |tell| tell(self.owner.ctx, sent.type, sent.stream);
        }
    }

    /// A best-effort bye straight onto the link, then the link's own close.
    pub fn close(self: *Endpoint, code: config.Close) void {
        if (self.closed) return;
        var out: [64]u8 = undefined;
        const json = std.fmt.bufPrint(out[config.header_bytes..], "{{\"code\":\"{s}\"}}", .{@tagName(code)}) catch "";
        frame.writeHeader(&out, .bye, 0, true, json.len);
        if (!self.link.closed) _ = self.link.send(out[0 .. config.header_bytes + json.len]);
        self.link.close(code);
        self.ended(code);
    }

    fn ended(self: *Endpoint, code: config.Close) void {
        if (self.closed) return;
        self.closed = true;
        self.close_code = code;
        for (self.outbox.items) |o| freeOut(self.gpa, o);
        self.outbox.clearRetainingCapacity();
        self.turns.clearRetainingCapacity();
        self.waiting = 0;
        self.rx.clear();
        self.owner.closed(self.owner.ctx, code);
    }

    /// The link ended from its far side.
    pub fn linkEnded(self: *Endpoint, code: config.Close) void {
        self.link.ended(code);
        self.ended(code);
    }
};
