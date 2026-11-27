//! The guest's end of a pairing (contracts/pair/pair-contract.md §3, §5, §6a): the hello, each
//! server request as a stream answered by the host, the request's silence timeout, the live feed's
//! events and the host's focus. Browser twin: browser/js/net/pair/tunnel.js; desktop PairTunnel.
const std = @import("std");
const config = @import("../config.zig");
const addressMod = @import("../address.zig");
const frame = @import("../wire/frame.zig");
const message = @import("../wire/message.zig");
const depth = @import("../wire/depth.zig");
const Pool = @import("../wire/reassembler.zig").Pool;
const endpoint = @import("../link/endpoint.zig");
const Link = @import("../link/link.zig").Link;
const focusMod = @import("focus.zig");
const chatMod = @import("chat.zig");

/// One request in flight; it lives on the caller's side, the tunnel only points at it.
pub const Call = struct {
    stream: u32 = 0,
    done: bool = false,
    /// `invalid`: a JSON answer nested past `caps.maxJsonDepth`, refused before anything parses it (§4).
    failure: ?enum { timeout, ended, invalid } = null,
    /// A GET of a file or a chat picture: its 2xx body is the picture's bytes, never parsed.
    raw: bool = false,
    status: u16 = 0,
    /// The response body, owned by the tunnel's allocator.
    body: []u8 = &.{},
    deadline: i64 = std.math.maxInt(i64),
};

pub const Header = struct { name: []const u8, value: []const u8 };

/// Project events kept for the feed; past it the oldest go (the version guard re-reads anyway).
pub const max_events = 256;

pub const Tunnel = struct {
    gpa: std.mem.Allocator,
    ep: endpoint.Endpoint,
    welcomed: bool = false,
    peer_buf: config.NameBuf = undefined,
    peer_len: usize = 0,
    address_buf: addressMod.Buf = undefined,
    address_len: usize = 0,
    pending: std.AutoArrayHashMapUnmanaged(u32, *Call) = .empty,
    next_stream: u32 = 1,
    hello_deadline: i64,
    now: i64,
    events: std.ArrayList([]u8) = .empty,
    focus: focusMod.Latest = .{},
    chat: chatMod.Queue = .{},
    /// What the host lets this guest do (§6b), from the welcome on; a welcome without one makes an editor.
    access: config.Access = .edit,
    /// What the unfinished responses hold together (§4).
    pool: Pool = .{ .cap = (config.Caps{}).maxGuestBytes },

    pub fn create(gpa: std.mem.Allocator, link: Link, hello: []const u8, now: i64) !*Tunnel {
        const t = try gpa.create(Tunnel);
        const owner = endpoint.Owner{ .ctx = t, .message = onMessage, .closed = onClosed, .sent = onSent };
        t.* = .{ .gpa = gpa, .ep = .init(gpa, link, .guest, .{}, owner, now), .hello_deadline = now + (config.Timing{}).helloTimeoutMs, .now = now };
        t.ep.rx.hooks = .{ .ctx = t, .awaiting = awaiting, .progress = progress };
        t.ep.rx.pool = &t.pool;
        _ = t.ep.queueCopy(.hello, 0, hello);
        return t;
    }

    pub fn destroy(self: *Tunnel) void {
        self.ep.close(.leaving);
        self.failAll();
        self.pending.deinit(self.gpa);
        for (self.events.items) |e| self.gpa.free(e);
        self.events.deinit(self.gpa);
        self.focus.deinit(self.gpa);
        self.chat.deinit(self.gpa);
        self.ep.deinit();
        self.gpa.destroy(self);
    }

    pub fn address(self: *const Tunnel) []const u8 {
        return self.address_buf[0..self.address_len];
    }

    pub fn peerName(self: *const Tunnel) []const u8 {
        return self.peer_buf[0..self.peer_len];
    }

    /// Sends one request; `call` is answered once done is set.
    pub fn start(self: *Tunnel, call: *Call, method: []const u8, path: []const u8, query: []const u8, headers: []const Header, body: []const u8) !void {
        if (!self.welcomed or self.ep.closed) return error.NotConnected;
        if (body.len > self.ep.rx.caps.maxBodyBytes) return error.TooLarge;
        if (self.inFlight() >= self.ep.rx.caps.maxStreams) return error.Busy;
        var out: std.Io.Writer.Allocating = .init(self.gpa);
        defer out.deinit();
        var js: std.json.Stringify = .{ .writer = &out.writer };
        try headJson(&js, method, path, query, headers);
        const bytes = try frame.streamBody(self.gpa, out.written(), body);
        errdefer self.gpa.free(bytes);
        call.* = .{ .stream = self.next_stream, .raw = !depth.readsJson(method, path, 200) };
        try self.pending.put(self.gpa, call.stream, call);
        self.next_stream += 2;
        _ = self.ep.queue(.request, call.stream, bytes);
    }

    /// The requests the host still counts open (§4): those awaiting an answer, and the cancelled ones until their FIN.
    pub fn inFlight(self: *const Tunnel) usize {
        return self.pending.count() + self.ep.rx.dropping.items.len;
    }

    fn headJson(js: *std.json.Stringify, method: []const u8, path: []const u8, query: []const u8, headers: []const Header) !void {
        try js.beginObject();
        inline for (.{ "method", "path", "query" }, .{ method, path, query }) |k, v| {
            try js.objectField(k);
            try js.write(v);
        }
        try js.objectField("headers");
        try js.beginObject();
        var lower: [64]u8 = undefined;
        for (headers) |h| {
            if (h.name.len > lower.len) return error.TooLarge;
            try js.objectField(std.ascii.lowerString(&lower, h.name));
            try js.write(h.value);
        }
        try js.endObject();
        try js.endObject();
    }

    /// The caller gave up on `call` (a Ctrl-C): its answer is no longer wanted.
    pub fn abandon(self: *Tunnel, call: *Call) void {
        if (!self.pending.swapRemove(call.stream)) return;
        if (!self.ep.closed) self.ep.cancel(call.stream);
    }

    pub fn tick(self: *Tunnel, now: i64) void {
        self.now = now;
        if (!self.welcomed and now > self.hello_deadline) self.ep.close(.idle);
        var i: usize = 0;
        while (i < self.pending.count()) {
            const c = self.pending.values()[i];
            if (now < c.deadline) {
                i += 1;
                continue;
            }
            self.pending.swapRemoveAt(i);
            c.failure = .timeout;
            c.done = true;
            self.ep.cancel(c.stream);
        }
        self.ep.tick(now);
    }

    fn failAll(self: *Tunnel) void {
        for (self.pending.values()) |c| {
            c.failure = .ended;
            c.done = true;
        }
        self.pending.clearRetainingCapacity();
    }

    fn awaiting(ctx: ?*anyopaque, stream: u32) bool {
        const self: *Tunnel = @ptrCast(@alignCast(ctx.?));
        return self.pending.contains(stream);
    }

    /// Each frame of an answer re-arms its silence timer.
    fn progress(ctx: ?*anyopaque, stream: u32) void {
        const self: *Tunnel = @ptrCast(@alignCast(ctx.?));
        const c = self.pending.get(stream) orelse return;
        if (c.deadline != std.math.maxInt(i64)) c.deadline = self.now + (config.Timing{}).requestTimeoutMs;
    }

    fn onSent(ctx: ?*anyopaque, t: config.FrameType, stream: u32) void {
        const self: *Tunnel = @ptrCast(@alignCast(ctx.?));
        if (t != .request) return;
        if (self.pending.get(stream)) |c| c.deadline = self.now + (config.Timing{}).requestTimeoutMs;
    }

    fn onClosed(ctx: ?*anyopaque, _: config.Close) void {
        const self: *Tunnel = @ptrCast(@alignCast(ctx.?));
        self.failAll();
    }

    fn onMessage(ctx: ?*anyopaque, msg: *message.Message) void {
        const self: *Tunnel = @ptrCast(@alignCast(ctx.?));
        defer msg.deinit(self.gpa);
        if (msg.type == .welcome) return self.welcome(msg);
        if (!self.welcomed) return self.ep.close(.beforeHello);
        if (msg.type == .response) {
            const c = (self.pending.fetchSwapRemove(msg.stream) orelse return).value;
            c.status = msg.status();
            c.done = true;
            c.body = msg.takeBody(self.gpa) catch {
                c.failure = .ended;
                return;
            };
            if (c.raw and c.status < 300) return;
            if (!depth.within(c.body, self.ep.rx.caps.maxJsonDepth)) c.failure = .invalid else depth.mendSurrogates(c.body);
            return;
        }
        if (msg.type != .event) return;
        const kind = msg.str("type") orelse "";
        if (std.mem.eql(u8, kind, "focus")) return self.focus.take(self.gpa, msg.object(), self.ep.rx.caps);
        if (std.mem.eql(u8, kind, "access")) return self.takeAccess(msg.str("access"));
        if (std.mem.startsWith(u8, kind, "chat")) return self.chat.take(self.gpa, msg.object(), self.ep.rx.caps);
        const json = self.gpa.dupe(u8, msg.bytes) catch return;
        if (self.events.items.len == max_events) self.gpa.free(self.events.orderedRemove(0));
        self.events.append(self.gpa, json) catch self.gpa.free(json);
    }

    fn welcome(self: *Tunnel, msg: *const message.Message) void {
        if (self.welcomed) return self.ep.close(.badStream);
        const v = message.intOf(msg.object().get("v") orelse .null) orelse 0;
        const link_id = msg.str("linkId") orelse "";
        if (v != config.protocol_version) return self.ep.close(.versionMismatch);
        const addr = addressMod.pairAddress(&self.address_buf, link_id) orelse return self.ep.close(.badJson);
        self.address_len = addr.len;
        self.peer_len = config.cleanName(&self.peer_buf, msg.str("name") orelse "", self.ep.rx.caps.maxNameChars).len;
        self.takeAccess(msg.str("access"));
        self.welcomed = true;
    }

    /// Only `edit` or `view` is taken; any other word leaves the access as it was.
    fn takeAccess(self: *Tunnel, word: ?[]const u8) void {
        self.access = std.meta.stringToEnum(config.Access, word orelse return) orelse return;
    }

    /// The oldest project event's JSON, owned by the tunnel's allocator; null when none.
    pub fn takeEvent(self: *Tunnel) ?[]u8 {
        if (self.events.items.len == 0) return null;
        return self.events.orderedRemove(0);
    }
};
