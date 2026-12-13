//! One side's inbound half (contracts/pair/pair-contract.md §3–§4): frames in, whole messages out,
//! every cap checked as bytes arrive. Any violation is the close code the link ends with.
//! Browser twin: browser/js/net/pair/frames.js Reassembler; desktop: PairReassembler.cpp.
const std = @import("std");
const config = @import("../config.zig");
const frame = @import("frame.zig");
const message = @import("message.zig");
const depth = @import("depth.zig");

const FrameType = config.FrameType;
pub const Message = message.Message;

pub const Role = enum { host, guest };

fn receives(role: Role, t: FrameType) bool {
    return switch (t) {
        .hello, .request, .cancel => role == .host,
        .welcome, .response, .event => role == .guest,
        .bye, .ping, .pong => true,
    };
}

fn isJson(t: FrameType) bool {
    return t == .hello or t == .welcome or t == .bye or t == .event;
}

/// What the owner answers about its streams: a guest's open requests, a host's welcome.
pub const Hooks = struct {
    ctx: ?*anyopaque = null,
    awaiting: ?*const fn (ctx: ?*anyopaque, stream: u32) bool = null,
    admitted: ?*const fn (ctx: ?*anyopaque) bool = null,
    progress: ?*const fn (ctx: ?*anyopaque, stream: u32) void = null,
    /// §4: whether a request's body is wanted, asked once its head is whole and well-formed.
    wanted: ?*const fn (ctx: ?*anyopaque, method: []const u8, path: []const u8) bool = null,
    /// §4: the most a guest's response body on `stream` may hold, under `caps.maxBodyBytes`.
    body_cap: ?*const fn (ctx: ?*anyopaque, stream: u32) usize = null,
};

/// §4 `caps.maxGuestBytes`: what unfinished requests (every guest link of a host) or responses (one
/// guest) hold together. Past `cap`, `evict` closes the link holding most and is true, or is false
/// when that is the crossing link `rx` (on a tie too), which then ends `bodyTooLarge`.
pub const Pool = struct {
    cap: usize,
    held: usize = 0,
    ctx: ?*anyopaque = null,
    evict: ?*const fn (ctx: ?*anyopaque, rx: *Reassembler) bool = null,
};

/// `size` counts every byte that arrived, `kept` those charged to the pool; `skip` drops the body unbuffered;
/// `cap` is the most its body may hold.
const Partial = struct { bytes: std.ArrayList(u8) = .empty, size: usize = 0, kept: usize = 0, head_len: ?usize = null, judged: bool = false, skip: bool = false, cap: usize = 0 };

pub const Reassembler = struct {
    gpa: std.mem.Allocator,
    role: Role,
    caps: config.Caps = .{},
    hooks: Hooks = .{},
    open: std.AutoArrayHashMapUnmanaged(u64, Partial) = .empty,
    /// Cancelled streams whose response frames are dropped up to FIN, oldest first.
    dropping: std.ArrayList(u32) = .empty,
    last_request: u32 = 0,
    last_event: u32 = 0,
    /// Null for the host's own link and for a test's bare receiver: nothing is pooled.
    pool: ?*Pool = null,
    /// This link's bytes in `pool`: its requests' as host, its responses' as guest.
    held: usize = 0,

    pub fn deinit(self: *Reassembler) void {
        self.clear();
        self.open.deinit(self.gpa);
        self.dropping.deinit(self.gpa);
    }

    /// Every unfinished message dropped and its bytes given back, as a closed link's are.
    pub fn clear(self: *Reassembler) void {
        while (self.open.count() != 0) self.drop(self.open.keys()[0]);
    }

    fn key(t: FrameType, stream: u32) u64 {
        return (@as(u64, @backingInt(t)) << 32) | stream;
    }

    fn drop(self: *Reassembler, k: u64) void {
        var p = self.take(k) orelse return;
        p.bytes.deinit(self.gpa);
    }

    /// The stream leaves the open set, and its pooled bytes the link's count.
    fn take(self: *Reassembler, k: u64) ?Partial {
        const p = (self.open.fetchSwapRemove(k) orelse return null).value;
        self.held -= p.kept;
        if (self.pool) |pool| pool.held -= p.kept;
        return p;
    }

    /// The guest cancelled `stream`: every later frame of its response up to FIN is dropped.
    pub fn forget(self: *Reassembler, stream: u32) !void {
        self.drop(key(.response, stream));
        if (std.mem.indexOfScalar(u32, self.dropping.items, stream)) |i| _ = self.dropping.orderedRemove(i);
        try self.dropping.append(self.gpa, stream);
        if (self.dropping.items.len > self.caps.maxStreams) _ = self.dropping.orderedRemove(0);
    }

    /// The message this frame completed, or null; the caller owns it.
    pub fn push(self: *Reassembler, bytes: []const u8) !?Message {
        const f = try frame.decode(bytes, self.caps);
        if (!receives(self.role, f.type)) return error.unexpectedType;
        const h = self.hooks;
        if (f.type == .request or f.type == .cancel) if (h.admitted) |ok| if (!ok(h.ctx)) return error.beforeHello;
        if (f.type == .response) {
            if (std.mem.indexOfScalar(u32, self.dropping.items, f.stream)) |i| {
                if (!f.fin) return null;
                _ = self.dropping.orderedRemove(i);
                if (h.progress) |tell| tell(h.ctx, f.stream);
                return null;
            }
        }
        try self.checkStream(f);
        if (f.type == .response) if (h.progress) |tell| tell(h.ctx, f.stream);
        if (f.type == .cancel or f.type == .ping or f.type == .pong) {
            if (f.payload.len != 0 or !f.fin) return error.badFrame;
            if (f.type == .cancel) self.drop(key(.request, f.stream));
            return .{ .type = f.type, .stream = f.stream };
        }
        const k = key(f.type, f.stream);
        if (!self.open.contains(k)) try self.admit(f);
        const gop = try self.open.getOrPut(self.gpa, k);
        if (!gop.found_existing) gop.value_ptr.* = .{ .cap = self.bodyCap(f) };
        try self.append(f.type, gop.value_ptr, f.payload);
        if (!f.fin) return null;
        var p = self.take(k).?;
        errdefer p.bytes.deinit(self.gpa);
        const head_len = p.head_len;
        if (!isJson(f.type) and (head_len == null or p.size < 4 + head_len.?)) return error.badHead;
        const all = try p.bytes.toOwnedSlice(self.gpa);
        var msg = try message.finish(self.gpa, f.type, f.stream, all, if (isJson(f.type)) null else head_len, self.caps);
        msg.bodiless = p.skip;
        return msg;
    }

    fn bodyCap(self: *const Reassembler, f: frame.Frame) usize {
        const ask = self.hooks.body_cap orelse return self.caps.maxBodyBytes;
        return if (f.type == .response) @min(self.caps.maxBodyBytes, ask(self.hooks.ctx, f.stream)) else self.caps.maxBodyBytes;
    }

    /// §4: requests and responses hold at most `maxStreams` open; the rest share one lane: a
    /// single-frame message may pass an unfinished one, a second one begun over several frames may not.
    fn admit(self: *const Reassembler, f: frame.Frame) frame.Violation!void {
        const laned = f.type == .request or f.type == .response;
        var n: usize = 0;
        for (self.open.keys()) |k| n += @intFromBool(isLaned(k) == laned);
        if (if (laned) n >= self.caps.maxStreams else n != 0 and !f.fin) return error.tooManyStreams;
    }

    fn isLaned(k: u64) bool {
        const t: u8 = @intCast(k >> 32);
        return t == @backingInt(FrameType.request) or t == @backingInt(FrameType.response);
    }

    fn checkStream(self: *Reassembler, f: frame.Frame) frame.Violation!void {
        const s = f.stream;
        switch (f.type) {
            .hello, .welcome, .bye, .ping, .pong => if (s != 0) return error.badStream,
            .event => {
                if (s == 0 or s % 2 != 0) return error.badStream;
                if (!self.open.contains(key(.event, s))) {
                    if (s <= self.last_event) return error.badStream;
                    self.last_event = s;
                }
            },
            .response => if (s % 2 != 1 or !(if (self.hooks.awaiting) |open| open(self.hooks.ctx, s) else false)) return error.badStream,
            .cancel => if (s % 2 != 1 or s > self.last_request) return error.badStream,
            .request => {
                if (s % 2 != 1) return error.badStream;
                if (!self.open.contains(key(.request, s))) {
                    if (s <= self.last_request) return error.badStream;
                    self.last_request = s;
                }
            },
        }
    }

    /// The caps in the order the browser checks them: the JSON cap, the head's, the body's, the
    /// head itself once whole, then the pool.
    fn append(self: *Reassembler, t: FrameType, p: *Partial, payload: []const u8) !void {
        p.size += payload.len;
        if (isJson(t)) {
            if (p.size > self.caps.maxJsonBytes) return error.jsonTooLarge;
            return p.bytes.appendSlice(self.gpa, payload);
        }
        if (!p.skip) try p.bytes.appendSlice(self.gpa, payload);
        if (p.head_len == null and p.size >= 4) {
            const hl = std.mem.readInt(u32, p.bytes.items[0..4], .big);
            if (hl > self.caps.maxHeadBytes) return error.headTooLarge;
            p.head_len = hl;
        }
        const hl = p.head_len orelse return self.charge(t, p);
        if (p.size > 4 + hl + p.cap) return error.bodyTooLarge;
        if (t == .request and !p.judged and p.size >= 4 + hl) try self.headIn(p, hl);
        try self.charge(t, p);
    }

    /// A request's head is whole: refused `badHead` unless it reads, and a body its owner does not
    /// want is dropped from here on, unbuffered.
    fn headIn(self: *Reassembler, p: *Partial, hl: usize) !void {
        p.judged = true;
        depth.mendSurrogates(p.bytes.items[4..][0..hl]);
        var head = try message.parseHead(self.gpa, .request, p.bytes.items[4..][0..hl], self.caps);
        defer head.deinit();
        const ask = self.hooks.wanted orelse return;
        const o = head.value.object;
        p.skip = !ask(self.hooks.ctx, o.get("method").?.string, o.get("path").?.string);
        if (p.skip) p.bytes.shrinkRetainingCapacity(4 + hl);
    }

    /// The bytes `p` keeps of what this side pools (what its peer streams it); past the pool's cap
    /// the link holding most is closed.
    fn charge(self: *Reassembler, t: FrameType, p: *Partial) !void {
        if (t != @as(FrameType, if (self.role == .host) .request else .response)) return;
        const now = p.bytes.items.len;
        self.held = self.held + now - p.kept;
        if (self.pool) |pool| pool.held = pool.held + now - p.kept;
        p.kept = now;
        const pool = self.pool orelse return;
        while (pool.held > pool.cap) if (!(pool.evict orelse return error.bodyTooLarge)(pool.ctx, self)) return error.bodyTooLarge;
    }
};
