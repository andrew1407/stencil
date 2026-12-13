//! One process's pairing (contracts/pair/pair-contract.md §1, §8): as host the store, the
//! responder's guests, the open invites and the own guest's tunnel; as guest the hand-over and the
//! tunnel. A pump thread owns every link and timer under `mutex`. Twin: session.js, controller.js.
const std = @import("std");
const config = @import("../config.zig");
const inboxMod = @import("../link/inbox.zig");
const handshake = @import("../link/handshake.zig");
const Host = @import("../host/host.zig").Host;
const Tunnel = @import("../guest/tunnel.zig").Tunnel;
const dispatch = @import("dispatch.zig");

pub const Role = enum { none, host, guest };
pub const State = enum { idle, hosting, joining, joined, ended };

pub const Invite = struct {
    hs: handshake.Handshake,
    secret_buf: [24]u8 = undefined,
    secret_len: usize = 0,
    created: i64,
    spent: bool = false,
    /// What its guest gets once let in (§6b).
    access: config.Access = config.access_default,
    verification: [config.verify_digits]u8 = undefined,
    has_verification: bool = false,

    pub fn secret(self: *const Invite) []const u8 {
        return self.secret_buf[0..self.secret_len];
    }

    /// Its hand-over let go and its secret wiped (§9: an offer is a bearer credential), then itself.
    pub fn destroy(self: *Invite, gpa: std.mem.Allocator) void {
        self.hs.deinit(gpa);
        std.crypto.secureZero(u8, &self.secret_buf);
        gpa.destroy(self);
    }
};

pub const Answer = struct {
    hs: handshake.Handshake,
    secret_buf: [24]u8 = undefined,
    secret_len: usize = 0,

    pub fn destroy(self: *Answer, gpa: std.mem.Allocator) void {
        self.hs.deinit(gpa);
        std.crypto.secureZero(u8, &self.secret_buf);
        gpa.destroy(self);
    }
};

/// The pairings the process holds, by inbox slot, for the server transport to find.
pub var registry: [inboxMod.max_slots]std.atomic.Value(?*Pairing) = @splat(.init(null));

/// How long the pump sleeps between rounds with nothing queued, in ms.
pub const beat_ms: i64 = 25;

pub const Pairing = struct {
    gpa: std.mem.Allocator,
    io: std.Io,
    mutex: std.Io.Mutex = .init,
    /// Broadcast after every pump round.
    cond: std.Io.Condition = .init,
    inbox: inboxMod.Inbox,
    thread: ?std.Thread = null,
    stopping: std.atomic.Value(bool) = .init(false),
    slot: u8 = 0,
    next_id: u32 = 1,
    name_buf: config.NameBuf = undefined,
    name_len: usize = 0,
    client_id: [10]u8 = undefined,
    opts: handshake.Options = .{},
    role: Role = .none,
    state: State = .idle,
    end_code: config.Close = .leaving,
    host: ?*Host = null,
    tunnel: ?*Tunnel = null,
    invites: std.ArrayList(*Invite) = .empty,
    answer: ?*Answer = null,
    /// Moves on every join, leave and end, so a reader can tell what changed.
    epoch: u64 = 0,

    /// A pairing whose pump runs until `destroy`; `name` names this device to its peers (§5).
    pub fn create(gpa: std.mem.Allocator, io: std.Io, device_name: []const u8, opts: handshake.Options) !*Pairing {
        const p = try gpa.create(Pairing);
        errdefer gpa.destroy(p);
        p.* = .{ .gpa = gpa, .io = io, .inbox = .{ .gpa = gpa, .io = io }, .opts = opts };
        p.name_len = config.cleanName(&p.name_buf, device_name, (config.Caps{}).maxNameChars).len;
        var raw: [8]u8 = undefined;
        io.random(&raw);
        p.client_id[0..2].* = "c_".*;
        for (raw, p.client_id[2..]) |b, *c| c.* = "abcdefghijklmnopqrstuvwxyz0123456789"[b % 36];
        p.slot = inboxMod.register(&p.inbox) orelse return error.TooManyPairings;
        errdefer inboxMod.unregister(p.slot);
        p.thread = try std.Thread.spawn(.{}, pump, .{p});
        registry[p.slot].store(p, .release);
        return p;
    }

    pub fn destroy(self: *Pairing) void {
        registry[self.slot].store(null, .release);
        self.lock();
        self.teardown(.leaving);
        self.unlock();
        self.stopping.store(true, .release);
        self.inbox.push(.{ .id = 0, .kind = .wake });
        if (self.thread) |t| t.join();
        inboxMod.unregister(self.slot);
        self.invites.deinit(self.gpa);
        self.inbox.deinit();
        self.gpa.destroy(self);
    }

    pub fn lock(self: *Pairing) void {
        self.mutex.lockUncancelable(self.io);
    }

    pub fn unlock(self: *Pairing) void {
        self.mutex.unlock(self.io);
    }

    /// What the next invite or answer gathers with; its slices stay the caller's until it sets others.
    pub fn setOptions(self: *Pairing, opts: handshake.Options) void {
        self.lock();
        defer self.unlock();
        self.opts = opts;
    }

    pub fn now(self: *Pairing) i64 {
        return std.Io.Clock.now(.awake, self.io).toMilliseconds();
    }

    pub fn name(self: *const Pairing) []const u8 {
        return self.name_buf[0..self.name_len];
    }

    /// A link id this pairing routes: its slot in the top byte.
    pub fn newId(self: *Pairing) u32 {
        const id = (@as(u32, self.slot) << 24) | (self.next_id & 0xffffff);
        self.next_id += 1;
        return id;
    }

    /// The hello this device sends a host, `secret` left out when empty (the own guest's); owned, wiped by
    /// `dropHello`. Written on the stack and wiped there, so no grown copy of the secret goes back unwiped.
    pub fn helloJson(self: *Pairing, secret: []const u8) ![]u8 {
        const Hello = struct { v: i64, name: []const u8, clientId: []const u8, secret: ?[]const u8 };
        const h = Hello{ .v = config.protocol_version, .name = self.name(), .clientId = &self.client_id, .secret = if (secret.len == 0) null else secret };
        var buf: [1024]u8 = undefined;
        defer std.crypto.secureZero(u8, &buf);
        var w: std.Io.Writer = .fixed(&buf);
        std.json.Stringify.value(h, .{ .emit_null_optional_fields = false }, &w) catch return error.TooLong;
        return self.gpa.dupe(u8, w.buffered());
    }

    pub fn dropHello(self: *Pairing, hello: []u8) void {
        std.crypto.secureZero(u8, hello);
        self.gpa.free(hello);
    }

    /// Everything this pairing took is given back: links, hand-overs, the host's store.
    pub fn teardown(self: *Pairing, code: config.Close) void {
        for (self.invites.items) |inv| inv.destroy(self.gpa);
        self.invites.clearRetainingCapacity();
        if (self.answer) |a| a.destroy(self.gpa);
        self.answer = null;
        if (self.tunnel) |t| t.destroy();
        self.tunnel = null;
        if (self.host) |h| h.destroy();
        self.host = null;
        if (self.role != .none) {
            self.state = .ended;
            self.end_code = code;
            self.epoch += 1;
        }
        self.role = .none;
    }

    /// Waits up to `ms` for the pump's next round; the caller holds the lock.
    pub fn waitRound(self: *Pairing, ms: i64) void {
        self.cond.waitTimeout(self.io, &self.mutex, .{ .duration = .{ .raw = .fromMilliseconds(ms), .clock = .awake } }) catch {};
    }

    fn pump(self: *Pairing) void {
        var events: std.ArrayList(inboxMod.Event) = .empty;
        defer events.deinit(self.gpa);
        while (!self.stopping.load(.acquire)) {
            self.inbox.drain(&events, beat_ms);
            self.lock();
            const t = self.now();
            for (events.items) |ev| {
                dispatch.event(self, ev, t);
                self.gpa.free(ev.bytes);
            }
            events.clearRetainingCapacity();
            dispatch.tick(self, t);
            self.cond.broadcast(self.io);
            self.unlock();
        }
        for (events.items) |ev| self.gpa.free(ev.bytes);
    }

    pub const startHosting = @import("ops.zig").startHosting;
    pub const invite = @import("ops.zig").invite;
    pub const accept = @import("ops.zig").accept;
    pub const inviteAccess = @import("access.zig").inviteAccess;
    pub const guestAccess = @import("access.zig").guestAccess;
    pub const removeGuest = @import("access.zig").removeGuest;
    pub const join = @import("ops.zig").join;
    pub const joinOffer = @import("ops.zig").joinOffer;
    pub const leave = @import("ops.zig").leave;
    pub const status = @import("status.zig").status;
    pub const setFocus = @import("ops.zig").setFocus;
    pub const shareChat = @import("chat.zig").shareChat;
    pub const chatEntry = @import("chat.zig").chatEntry;
    pub const chatPictures = @import("chat.zig").chatPictures;
    pub const chatShared = @import("chat.zig").chatShared;
    pub const chatStatus = @import("chat.zig").chatStatus;
    pub const takeChatPost = @import("chat.zig").takeChatPost;
    pub const chatPostDone = @import("chat.zig").chatPostDone;
    pub const chatSenderHere = @import("chat.zig").chatSenderHere;
    pub const admitLink = @import("access.zig").admitLink;
    pub const joinLink = @import("ops.zig").joinLink;
};
