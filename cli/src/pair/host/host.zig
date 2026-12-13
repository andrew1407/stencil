//! The host's end of a pairing (contracts/pair/pair-contract.md §5, §6, §6a): each joining link's
//! hello judged by the invite's secret, its requests answered by the responder, every store event
//! fanned out to every welcomed guest, and the focus it leads them to. Twin: host/guests.js.
const std = @import("std");
const config = @import("../config.zig");
const message = @import("../wire/message.zig");
const endpoint = @import("../link/endpoint.zig");
const Link = @import("../link/link.zig").Link;
const storeMod = @import("store.zig");
const responder = @import("responder.zig");
const chatMod = @import("chat.zig");
const guestsMod = @import("guests.zig");
const Pool = @import("../wire/reassembler.zig").Pool;

pub const Guest = struct {
    host: *Host,
    ep: endpoint.Endpoint,
    own: bool,
    welcomed: bool = false,
    access: config.Access = config.access_default,
    name_buf: config.NameBuf = undefined,
    name_len: usize = 0,
    secret_buf: [64]u8 = undefined,
    secret_len: usize = 0,
    tokens: responder.Tokens = .{},
    next_event: u32 = 2,
    hello_deadline: i64,
    verification: [config.verify_digits]u8 = undefined,
    has_verification: bool = false,

    pub fn name(self: *const Guest) []const u8 {
        return self.name_buf[0..self.name_len];
    }

    pub fn secret(self: *const Guest) []const u8 {
        return self.secret_buf[0..self.secret_len];
    }

    /// The invite's secret is wiped once the hello is judged, and with the guest.
    pub fn forgetSecret(self: *Guest) void {
        std.crypto.secureZero(u8, &self.secret_buf);
        self.secret_len = 0;
    }
};

pub const Host = struct {
    gpa: std.mem.Allocator,
    store: storeMod.Store,
    guests: std.ArrayList(*Guest) = .empty,
    name_buf: config.NameBuf = undefined,
    name_len: usize = 0,
    link_id: [12]u8 = undefined,
    /// The focus event guests follow (§6a), or null while the host leads none.
    focus_json: ?[]u8 = null,
    /// Set whenever a guest joins or leaves, for the session to read.
    changed: bool = false,
    chat: chatMod.Chat,
    /// Every guest link's unfinished requests together (§4); the host's own link is not in it.
    pool: Pool = .{ .cap = 0 },

    pub fn create(gpa: std.mem.Allocator, io: std.Io, host_name: []const u8) !*Host {
        const h = try gpa.create(Host);
        h.* = .{ .gpa = gpa, .store = .{ .gpa = gpa, .io = io }, .chat = .{ .gpa = gpa, .io = io, .caps = .{} } };
        h.store.announce = .{ .ctx = h, .func = announced };
        h.name_len = config.cleanName(&h.name_buf, host_name, h.store.caps.maxNameChars).len;
        const chars = "abcdefghijklmnopqrstuvwxyz0123456789";
        var raw: [12]u8 = undefined;
        io.random(&raw);
        for (raw, &h.link_id) |b, *c| c.* = chars[b % chars.len];
        return h;
    }

    pub fn destroy(self: *Host) void {
        for (self.guests.items) |g| {
            g.ep.close(.leaving);
            self.free(g);
        }
        self.guests.deinit(self.gpa);
        self.store.deinit();
        if (self.focus_json) |f| self.gpa.free(f);
        self.chat.deinit();
        self.gpa.destroy(self);
    }

    pub fn name(self: *const Host) []const u8 {
        return self.name_buf[0..self.name_len];
    }

    /// A joining link; `secret` is its invite's, "" only for the host's own guest.
    pub fn addLink(self: *Host, link: Link, secret: []const u8, own: bool, now: i64) !?*Guest {
        var l = link;
        const refused: ?config.Close = if (self.guests.items.len >= self.store.caps.maxGuests + 1) .tooManyGuests else if (secret.len > 64) .badSecret else null;
        if (refused) |code| {
            l.close(code);
            return null;
        }
        const g = self.gpa.create(Guest) catch |e| {
            l.close(.linkLost);
            return e;
        };
        errdefer self.gpa.destroy(g);
        const owner = endpoint.Owner{ .ctx = g, .message = onMessage, .closed = onClosed };
        g.* = .{ .host = self, .ep = .init(self.gpa, link, .host, self.store.caps, owner, now), .own = own, .hello_deadline = now + (config.Timing{}).helloTimeoutMs };
        guestsMod.attach(self, g);
        @memcpy(g.secret_buf[0..secret.len], secret);
        g.secret_len = secret.len;
        errdefer {
            g.ep.close(.linkLost);
            g.ep.deinit();
        }
        try self.guests.append(self.gpa, g);
        return g;
    }

    pub fn endpointFor(self: *Host, link_id: u32) ?*endpoint.Endpoint {
        for (self.guests.items) |g| if (g.ep.link.id == link_id) return &g.ep;
        return null;
    }

    /// Welcomed guests but the host's own.
    pub fn peers(self: *const Host) usize {
        var n: usize = 0;
        for (self.guests.items) |g| n += @intFromBool(g.welcomed and !g.own and !g.ep.closed);
        return n;
    }

    /// Guest links that hold a place, the host's own aside: welcomed, or yet to say hello.
    pub fn places(self: *const Host) usize {
        var n: usize = 0;
        for (self.guests.items) |g| n += @intFromBool(!g.own and !g.ep.closed);
        return n;
    }

    pub fn tick(self: *Host, now: i64) void {
        for (self.guests.items) |g| {
            if (!g.welcomed and now > g.hello_deadline) g.ep.close(.idle);
            g.ep.tick(now);
        }
    }

    /// Frees every guest whose link has ended.
    pub fn reap(self: *Host) void {
        var i: usize = 0;
        while (i < self.guests.items.len) {
            const g = self.guests.items[i];
            if (!g.ep.closed) {
                i += 1;
                continue;
            }
            _ = self.guests.swapRemove(i);
            self.free(g);
        }
    }

    fn free(self: *Host, g: *Guest) void {
        g.ep.deinit();
        g.forgetSecret();
        self.gpa.destroy(g);
    }

    pub fn send(g: *Guest, json: []const u8) void {
        const stream = g.next_event;
        g.next_event += 2;
        _ = g.ep.queueCopy(.event, stream, json);
    }

    fn broadcast(self: *Host, json: []const u8, own_too: bool) void {
        for (self.guests.items) |g| if (g.welcomed and !g.ep.closed and (own_too or !g.own)) send(g, json);
    }

    fn announced(ctx: ?*anyopaque, json: []const u8) void {
        const self: *Host = @ptrCast(@alignCast(ctx.?));
        self.broadcast(json, true);
    }

    /// Leads every guest to `project_id` (null: an empty editor); `lead` false stops leading.
    pub fn setFocus(self: *Host, lead: bool, project_id: ?[]const u8, project_name: []const u8) !void {
        if (self.focus_json) |f| self.gpa.free(f);
        self.focus_json = null;
        if (!lead) return;
        self.focus_json = try std.json.Stringify.valueAlloc(self.gpa, .{ .type = "focus", .projectId = project_id, .name = if (project_id == null) "" else project_name }, .{});
        self.broadcast(self.focus_json.?, false);
    }

    fn onClosed(ctx: ?*anyopaque, _: config.Close) void {
        const g: *Guest = @ptrCast(@alignCast(ctx.?));
        if (g.welcomed) g.host.changed = true;
    }

    fn onMessage(ctx: ?*anyopaque, msg: *message.Message) void {
        const g: *Guest = @ptrCast(@alignCast(ctx.?));
        defer msg.deinit(g.host.gpa);
        switch (msg.type) {
            .hello => guestsMod.judge(g.host, g, msg),
            .cancel => if (g.welcomed) g.ep.dropResponse(msg.stream),
            .request => g.host.request(g, msg),
            else => {},
        }
    }

    fn request(self: *Host, g: *Guest, msg: *message.Message) void {
        if (g.ep.queuedResponses() >= self.store.caps.maxStreams) return g.ep.close(.tooManyStreams);
        const req = responder.Request{
            .method = msg.str("method").?,
            .path = msg.str("path").?,
            .query = msg.str("query").?,
            .authorization = msg.header("authorization") orelse "",
            .if_none_match = msg.header("if-none-match") orelse "",
            .body = msg.body,
            .message = msg,
        };
        const res = responder.respond(self.gpa, &self.store, .{ .tokens = &g.tokens, .own = g.own, .access = if (msg.bodiless) .view else g.access, .chat = &self.chat, .name = g.name(), .link = g.ep.link.id }, req) catch
            responder.Response{ .status = 500, .content_type = "application/json", .body = self.gpa.dupe(u8, "{\"code\":\"internal\",\"message\":\"the host failed\"}") catch &.{} };
        const front = res.front(self.gpa) catch {
            res.deinit(self.gpa);
            return g.ep.close(.linkLost);
        };
        _ = g.ep.queueParts(.response, msg.stream, front, res.body, res.blob);
    }
};
