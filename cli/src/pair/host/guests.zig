//! What a host takes from each guest link (contracts/pair/pair-contract.md §4, §5): its hello, judged
//! in the contract's order, and its unfinished requests, which every guest link shares one pool of
//! `caps.maxGuestBytes` for — the link holding most closed past it — as each link's waiting frames
//! are held to the same. Browser twin: host/guests.js; corpus common/fixtures/pair/hello.json.
const std = @import("std");
const config = @import("../config.zig");
const message = @import("../wire/message.zig");
const reassembler = @import("../wire/reassembler.zig");
const hostMod = @import("host.zig");
const access = @import("access.zig");
const chatMod = @import("chat.zig");

const Host = hostMod.Host;
const Guest = hostMod.Guest;

/// A joining link's hooks and caps; the host's own link pools nothing and may wait on any backlog.
pub fn attach(h: *Host, g: *Guest) void {
    g.ep.rx.hooks = .{ .ctx = g, .admitted = admitted, .wanted = access.wanted };
    if (g.own) return;
    h.pool = .{ .cap = h.store.caps.maxGuestBytes, .held = h.pool.held, .ctx = h, .evict = evict };
    g.ep.rx.pool = &h.pool;
    g.ep.max_waiting = h.store.caps.maxGuestBytes;
}

fn admitted(ctx: ?*anyopaque) bool {
    const g: *Guest = @ptrCast(@alignCast(ctx.?));
    return g.welcomed;
}

/// The pool passed its cap on `rx`'s frame: the guest link holding most is closed `bodyTooLarge`
/// and true, or false when that is `rx`'s own, a tie included.
pub fn evict(ctx: ?*anyopaque, rx: *reassembler.Reassembler) bool {
    const h: *Host = @ptrCast(@alignCast(ctx.?));
    var most = rx.held;
    var victim: ?*Guest = null;
    for (h.guests.items) |g| if (!g.own and !g.ep.closed and &g.ep.rx != rx and g.ep.rx.held > most) {
        most = g.ep.rx.held;
        victim = g;
    };
    (victim orelse return false).ep.close(.bodyTooLarge);
    return true;
}

fn sameSecret(a: []const u8, b: []const u8) bool {
    var diff: usize = a.len ^ b.len;
    for (0..@max(a.len, b.len)) |i| diff |= @as(usize, if (i < a.len) a[i] else 0) ^ @as(usize, if (i < b.len) b[i] else 0);
    return diff == 0;
}

/// One hello: the version, the name kept, the invite's secret, room among the guests; then the
/// welcome, the focus and the shared chat. The secret is wiped from the guest and the message after.
pub fn judge(h: *Host, g: *Guest, msg: *message.Message) void {
    defer forget(g, msg);
    if (g.welcomed) return g.ep.close(.badStream);
    const v = msg.object().get("v") orelse return g.ep.close(.versionMismatch);
    if ((message.intOf(v) orelse 0) != config.protocol_version) return g.ep.close(.versionMismatch);
    g.name_len = config.cleanName(&g.name_buf, msg.str("name") orelse "", h.store.caps.maxNameChars).len;
    if (!g.own) {
        if (g.secret_len == 0) return g.ep.close(.refused);
        if (!sameSecret(msg.str("secret") orelse "", g.secret())) return g.ep.close(.badSecret);
        if (h.peers() >= h.store.caps.maxGuests) return g.ep.close(.tooManyGuests);
    }
    g.welcomed = true;
    if (g.own) g.access = .edit;
    const welcome = std.json.Stringify.valueAlloc(h.gpa, .{ .v = config.protocol_version, .name = h.name(), .linkId = @as([]const u8, &h.link_id), .access = @tagName(g.access) }, .{}) catch return g.ep.close(.linkLost);
    _ = g.ep.queue(.welcome, 0, welcome);
    if (h.focus_json) |f| if (!g.own) Host.send(g, f);
    if (h.chat.on and !g.own) chatMod.replay(g);
    h.changed = true;
}

fn forget(g: *Guest, msg: *message.Message) void {
    g.forgetSecret();
    std.crypto.secureZero(u8, msg.bytes);
    const v = msg.object().get("secret") orelse return;
    if (v == .string) std.crypto.secureZero(u8, @constCast(v.string));
}
