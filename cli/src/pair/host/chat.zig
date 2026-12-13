//! The host's shared chat (contracts/pair/pair-contract.md §6c): the transcript every guest is sent,
//! the last `caps.maxChatEntries` entries by id, and the guests' messages — `caps.maxChatPending` at
//! most — waiting for the console to answer them in turn. Browser twin: host/guests.js.
const std = @import("std");
const config = @import("../config.zig");
const hostMod = @import("host.zig");
const pictures = @import("pictures.zig");

pub const Role = enum { user, assistant };
pub const Picture = pictures.Picture;

/// `images` are borrowed: the chat holds its own copies, each under an id of its own (§6c).
pub const Entry = struct { id: u32, role: Role, text: []const u8, by: []const u8 = "", pending: bool = false, images: []const Picture = &.{} };

/// A guest's message: its sender's link, name and words (owned), and the access the sender has
/// when the message is taken, not when it was sent.
pub const Post = struct {
    link: u32 = 0,
    name: []u8,
    access: config.Access = config.access_default,
    text: []u8,
    images: []const Picture = &.{},

    pub fn deinit(self: *Post, gpa: std.mem.Allocator) void {
        gpa.free(self.name);
        gpa.free(self.text);
        pictures.freeAll(gpa, self.images);
    }
};

const Kept = struct { id: u32, role: Role, text: []u8, by: []u8, json: []u8 };

fn free(gpa: std.mem.Allocator, k: Kept) void {
    gpa.free(k.text);
    gpa.free(k.by);
    gpa.free(k.json);
}

const WireRef = struct { id: []const u8, type: []const u8 };
const Wire = struct { type: []const u8 = "chatEntry", id: u32, role: []const u8, text: []const u8, by: []const u8, pending: bool, images: ?[]const WireRef = null };

/// `text` up to its first `max` characters, never splitting one.
pub fn cut(text: []const u8, max: usize) []const u8 {
    var view = std.unicode.Utf8View.init(text) catch return text[0..@min(text.len, max)];
    var it = view.iterator();
    var n: usize = 0;
    while (n < max) : (n += 1) _ = it.nextCodepointSlice() orelse return text;
    return text[0..it.i];
}

pub const Chat = struct {
    gpa: std.mem.Allocator,
    io: std.Io,
    caps: config.Caps,
    on: bool = false,
    /// Whether the host's assistant answers (§6c `chatStatus`), sent after each transcript and as it changes.
    ready: bool = false,
    entries: std.ArrayList(Kept) = .empty,
    posts: std.ArrayList(Post) = .empty,
    /// A taken message is still being answered, and its sender's link; it waits with the queued ones until settled.
    answering: bool = false,
    answering_link: u32 = 0,
    /// The pictures the kept entries show, `caps.maxChatImageStore` bytes at most.
    pictures: pictures.Store = .{},

    pub fn deinit(self: *Chat) void {
        self.clear();
        self.entries.deinit(self.gpa);
        self.pictures.deinit(self.gpa);
        for (self.posts.items) |*p| p.deinit(self.gpa);
        self.posts.deinit(self.gpa);
    }

    fn clear(self: *Chat) void {
        for (self.entries.items) |k| free(self.gpa, k);
        self.entries.clearRetainingCapacity();
        self.pictures.clear(self.gpa);
    }

    /// `e` as the wire carries it, replacing any entry of its id in its place and its pictures; the transcript
    /// keeps its newest.
    pub fn keep(self: *Chat, e: Entry) ![]const u8 {
        var nb: config.NameBuf = undefined;
        const by = if (e.role == .user) config.cleanName(&nb, e.by, self.caps.maxNameChars) else "";
        const text = cut(e.text, self.caps.maxChatChars);
        self.pictures.dropEntry(self.gpa, e.id);
        errdefer self.pictures.dropEntry(self.gpa, e.id);
        const refs = try self.gpa.alloc(pictures.Ref, @min(e.images.len, self.caps.maxChatImages));
        defer self.gpa.free(refs);
        const wire = try self.gpa.alloc(WireRef, refs.len);
        defer self.gpa.free(wire);
        var n: usize = 0;
        // §6c: a picture past caps.maxChatImageBytes is never held, so no guest is sent one.
        for (e.images[0..refs.len]) |p| if (p.bytes.len <= self.caps.maxChatImageBytes) if (try self.pictures.add(self.gpa, self.io, self.caps.maxChatImageStore, e.id, p)) |r| {
            refs[n] = r;
            wire[n] = .{ .id = &refs[n].id, .type = r.type.word() };
            n += 1;
        };
        const json = try std.json.Stringify.valueAlloc(self.gpa, Wire{ .id = e.id, .role = @tagName(e.role), .text = text, .by = by, .pending = e.pending, .images = if (n == 0) null else wire[0..n] }, .{ .emit_null_optional_fields = false });
        errdefer self.gpa.free(json);
        const t = try self.gpa.dupe(u8, text);
        errdefer self.gpa.free(t);
        const b = try self.gpa.dupe(u8, by);
        errdefer self.gpa.free(b);
        const kept: Kept = .{ .id = e.id, .role = e.role, .text = t, .by = b, .json = json };
        // A replaced entry keeps its place (§6c); a new one is the newest.
        for (self.entries.items) |*k| if (k.id == e.id) {
            free(self.gpa, k.*);
            k.* = kept;
            return json;
        };
        try self.entries.append(self.gpa, kept);
        while (self.entries.items.len > self.caps.maxChatEntries) {
            const old = self.entries.orderedRemove(0);
            self.pictures.dropEntry(self.gpa, old.id);
            free(self.gpa, old);
        }
        return json;
    }

    /// How many guests' messages wait (§6c `caps.maxChatPending`), the one being answered among them.
    pub fn waiting(self: *const Chat) usize {
        return self.posts.items.len + @intFromBool(self.answering);
    }

    /// How many of them one guest's link sent (§6c `caps.maxChatPendingPerGuest`).
    pub fn waitingFrom(self: *const Chat, link: u32) usize {
        var n: usize = @intFromBool(self.answering and self.answering_link == link);
        for (self.posts.items) |p| n += @intFromBool(p.link == link);
        return n;
    }

    /// Shares or stops; stopping forgets every message still queued, every entry and every picture.
    pub fn setOn(self: *Chat, on: bool) void {
        self.on = on;
        if (on) return;
        self.dropPosts();
        self.clear();
    }

    /// A guest's message, kept for the console, taking `images` (the chat's allocator's) even on failure;
    /// the route has checked `waiting` first.
    pub fn post(self: *Chat, link: u32, name: []const u8, text: []const u8, images: []const Picture) !void {
        errdefer pictures.freeAll(self.gpa, images);
        const n = try self.gpa.dupe(u8, name);
        errdefer self.gpa.free(n);
        const t = try self.gpa.dupe(u8, text);
        errdefer self.gpa.free(t);
        try self.posts.append(self.gpa, .{ .link = link, .name = n, .text = t, .images = images });
    }

    /// The oldest message waiting, the caller's to `deinit` and then to `settled`; null when none is.
    pub fn takePost(self: *Chat) ?Post {
        if (self.posts.items.len == 0) return null;
        self.answering = true;
        self.answering_link = self.posts.items[0].link;
        return self.posts.orderedRemove(0);
    }

    fn dropPosts(self: *Chat) void {
        for (self.posts.items) |*p| p.deinit(self.gpa);
        self.posts.clearRetainingCapacity();
    }
};

/// The oldest waiting message whose sender is still a guest, with the access it has now (§6c): a
/// message from a guest since removed or gone is dropped unanswered.
pub fn takePost(h: *hostMod.Host) ?Post {
    while (h.chat.takePost()) |taken| {
        var post = taken;
        for (h.guests.items) |g| if (g.ep.link.id == post.link and g.welcomed and !g.ep.closed) {
            post.access = g.access;
            return post;
        };
        post.deinit(h.gpa);
        h.chat.answering = false;
    }
    return null;
}

/// Starts sharing with `entries` (each guest's transcript restarting from them), or stops (`on` false).
pub fn share(h: *hostMod.Host, on: bool, entries: []const Entry) !void {
    const was = h.chat.on;
    h.chat.clear();
    h.chat.setOn(on);
    if (on) {
        for (entries) |e| _ = try h.chat.keep(e);
    }
    if (!on and !was) return;
    for (h.guests.items) |g| if (g.welcomed and !g.ep.closed and !g.own) replay(g);
}

/// One entry added or changed while sharing, sent to every guest but the host's own.
pub fn entry(h: *hostMod.Host, e: Entry) !void {
    if (!h.chat.on) return;
    const json = try h.chat.keep(e);
    for (h.guests.items) |g| if (g.welcomed and !g.ep.closed and !g.own) hostMod.Host.send(g, json);
}

/// An answer's pictures, made after its entry settled (§6c: what the answer made), sent with it again.
pub fn answerPictures(h: *hostMod.Host, id: u32, images: []const Picture) !void {
    if (!h.chat.on or images.len == 0) return;
    for (h.chat.entries.items) |k| if (k.id == id) return entry(h, .{ .id = id, .role = k.role, .text = k.text, .by = k.by, .images = images });
}

/// Whether the host's assistant answers, sent to every guest but the own while it shares.
pub fn status(h: *hostMod.Host, ready: bool) void {
    h.chat.ready = ready;
    if (!h.chat.on) return;
    for (h.guests.items) |g| if (g.welcomed and !g.ep.closed and !g.own) hostMod.Host.send(g, statusJson(ready));
}

fn statusJson(ready: bool) []const u8 {
    return if (ready) "{\"type\":\"chatStatus\",\"ready\":true}" else "{\"type\":\"chatStatus\",\"ready\":false}";
}

/// What a guest is sent on a start, a stop and its welcome: on or off, then the transcript oldest first
/// and whether the host's assistant answers.
pub fn replay(g: *hostMod.Guest) void {
    const c = &g.host.chat;
    hostMod.Host.send(g, if (c.on) "{\"type\":\"chat\",\"on\":true}" else "{\"type\":\"chat\",\"on\":false}");
    if (!c.on) return;
    for (c.entries.items) |k| hostMod.Host.send(g, k.json);
    hostMod.Host.send(g, statusJson(c.ready));
}
