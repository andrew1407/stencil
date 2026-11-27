//! What the console asks of a pairing (contracts/pair/pair-contract.md §1, §8): host with the own
//! guest's tunnel, make an invite, accept a guest's answer, join a host from its invite, lead the
//! guests, leave. Each holds the lock and waits on the pump's rounds. Twin: controller.js.
const std = @import("std");
const config = @import("../config.zig");
const codes = @import("../codes/codes.zig");
const verify = @import("../codes/verify.zig");
const rtc = @import("../link/rtc.zig");
const handshake = @import("../link/handshake.zig");
const Host = @import("../host/host.zig").Host;
const Tunnel = @import("../guest/tunnel.zig").Tunnel;
const Link = @import("../link/link.zig").Link;
const pairing = @import("pairing.zig");
const dispatch = @import("dispatch.zig");

const Pairing = pairing.Pairing;

/// The own guest's hello and welcome never leave the process; this is slack, not a network wait.
const own_welcome_ms: i64 = 5000;

pub fn startHosting(p: *Pairing) !void {
    p.lock();
    defer p.unlock();
    if (p.role != .none) return error.AlreadyPairing;
    const host = try Host.create(p.gpa, p.io, p.name());
    const now = p.now();
    const t = blk: {
        errdefer host.destroy();
        const a = p.newId();
        const b = p.newId();
        _ = (try host.addLink(.{ .id = a, .body = .{ .loopback = b }, .inbox = &p.inbox }, "", true, now)) orelse return error.LinkRefused;
        const hello = try p.helloJson("");
        defer p.dropHello(hello);
        break :blk try Tunnel.create(p.gpa, .{ .id = b, .body = .{ .loopback = a }, .inbox = &p.inbox }, hello, now);
    };
    p.host = host;
    t.ep.rx.pool = null; // §4: the host's own guest holds its own host's answers to no cap
    p.tunnel = t;
    p.role = .host;
    p.state = .hosting;
    p.epoch += 1;
    while (p.tunnel == t and !t.welcomed) {
        if (p.now() > now + own_welcome_ms) {
            p.teardown(.linkLost);
            return error.Timeout;
        }
        p.waitRound(pairing.beat_ms);
    }
    if (p.tunnel != t) return error.Ended;
}

fn holds(p: *Pairing, inv: *pairing.Invite) bool {
    return std.mem.indexOfScalar(*pairing.Invite, p.invites.items, inv) != null;
}

/// A fresh invite code (owned); open invites and guests stay within `caps.maxGuests`. An answer
/// names no invite, so one waits unanswered at a time: a second is `InviteOpen` until it is spent or expires.
pub fn invite(p: *Pairing) ![]u8 {
    p.lock();
    defer p.unlock();
    const host = p.host orelse return error.NotHosting;
    if (!rtc.enabled) return error.PairingUnavailable;
    for (p.invites.items) |open| if (!open.spent) return error.InviteOpen;
    if (p.invites.items.len + host.peers() >= host.store.caps.maxGuests) return error.NoRoom;
    const now = p.now();
    const inv = blk: {
        const made = try p.gpa.create(pairing.Invite);
        errdefer p.gpa.destroy(made);
        made.* = .{ .hs = try handshake.Handshake.start(p.gpa, p.newId(), .offer, "", p.opts, now), .created = now };
        errdefer made.hs.deinit(p.gpa);
        var sb: codes.SecretBuf = undefined;
        defer std.crypto.secureZero(u8, &sb);
        const secret = codes.newSecret(p.io, &sb);
        @memcpy(made.secret_buf[0..secret.len], secret);
        made.secret_len = secret.len;
        try p.invites.append(p.gpa, made);
        break :blk made;
    };
    while (holds(p, inv) and inv.hs.sdp == null and !inv.hs.failed) p.waitRound(pairing.beat_ms);
    if (!holds(p, inv) or inv.hs.sdp == null) {
        if (holds(p, inv)) dispatch.dropInvite(p, std.mem.indexOfScalar(*pairing.Invite, p.invites.items, inv).?);
        return error.RtcFailed;
    }
    return offerCode(p, inv);
}

/// The gathered invite's code; one that cannot be made drops the invite, so the next may open.
pub fn offerCode(p: *Pairing, inv: *pairing.Invite) ![]u8 {
    return codes.encode(p.gpa, .offer, inv.hs.sdp.?, inv.secret(), p.name()) catch |e| {
        if (holds(p, inv)) dispatch.dropInvite(p, std.mem.indexOfScalar(*pairing.Invite, p.invites.items, inv).?);
        return e;
    };
}

pub const Accepted = struct {
    peer_buf: config.NameBuf = undefined,
    peer_len: usize = 0,
    verification: [config.verify_digits]u8 = undefined,
    verification_len: usize = 0,

    pub fn peer(self: *const Accepted) []const u8 {
        return self.peer_buf[0..self.peer_len];
    }
};

/// Lets the guest who answered the one unanswered invite in; a code that does not decode leaves it open.
pub fn accept(p: *Pairing, answer_code: []const u8, out: *Accepted) !void {
    var answer = try codes.decode(p.gpa, .answer, answer_code);
    defer answer.deinit(p.gpa);
    p.lock();
    defer p.unlock();
    if (p.host == null) return error.NotHosting;
    var i = p.invites.items.len;
    const inv = while (i > 0) {
        i -= 1;
        const x = p.invites.items[i];
        if (!x.spent and x.hs.sdp != null) break x;
    } else return error.NoInvite;
    inv.spent = true;
    inv.hs.open_deadline = p.now() + (config.Timing{}).helloTimeoutMs;
    const v = verify.ofSdp(&inv.verification, inv.hs.sdp.?, answer.sdp);
    inv.has_verification = v.len != 0;
    out.verification = inv.verification;
    out.verification_len = v.len;
    out.peer_len = config.cleanName(&out.peer_buf, answer.name, (config.Caps{}).maxNameChars).len;
    p.epoch += 1;
    inv.hs.applyAnswer(p.gpa, answer.sdp) catch |e| {
        dispatch.dropInvite(p, std.mem.indexOfScalar(*pairing.Invite, p.invites.items, inv).?);
        return e;
    };
}

pub const Joined = struct {
    /// The answer code to hand back, owned.
    code: []u8 = &.{},
    host_buf: config.NameBuf = undefined,
    host_len: usize = 0,
    verification: [config.verify_digits]u8 = undefined,
    verification_len: usize = 0,

    pub fn hostName(self: *const Joined) []const u8 {
        return self.host_buf[0..self.host_len];
    }
};

/// Answers a host's invite: the answer code resolves first; the link opens once the host applies it.
pub fn join(p: *Pairing, offer_code: []const u8, out: *Joined) !void {
    var offer = try codes.decode(p.gpa, .offer, offer_code);
    defer offer.deinit(p.gpa);
    return joinOffer(p, &offer, out);
}

/// As `join`, from an invite code the caller already decoded.
pub fn joinOffer(p: *Pairing, offer: *const codes.Payload, out: *Joined) !void {
    p.lock();
    defer p.unlock();
    if (p.role != .none) return error.AlreadyPairing;
    if (!rtc.enabled) return error.PairingUnavailable;
    const a = blk: {
        const made = try p.gpa.create(pairing.Answer);
        errdefer p.gpa.destroy(made);
        made.* = .{ .hs = try handshake.Handshake.start(p.gpa, p.newId(), .answer, offer.sdp, p.opts, p.now()) };
        break :blk made;
    };
    @memcpy(a.secret_buf[0..offer.secret.len], offer.secret);
    a.secret_len = offer.secret.len;
    p.answer = a;
    p.role = .guest;
    p.state = .joining;
    p.epoch += 1;
    while (p.answer == a and a.hs.sdp == null and !a.hs.failed) p.waitRound(pairing.beat_ms);
    if (p.answer != a) return error.RtcFailed;
    const sdp = a.hs.sdp orelse {
        p.teardown(.linkLost);
        return error.RtcFailed;
    };
    out.code = codes.encode(p.gpa, .answer, sdp, "", p.name()) catch |e| {
        p.teardown(.linkLost);
        return e;
    };
    out.host_len = config.cleanName(&out.host_buf, offer.name, (config.Caps{}).maxNameChars).len;
    out.verification_len = verify.ofSdp(&out.verification, sdp, offer.sdp).len;
}

/// As host, lets in an open link whose hello must carry `secret` (an accepted invite's).
pub fn admitLink(p: *Pairing, link: Link, secret: []const u8) !void {
    p.lock();
    defer p.unlock();
    const host = p.host orelse return error.NotHosting;
    _ = (try host.addLink(link, secret, false, p.now())) orelse return error.NoRoom;
}

/// Joins the host at the far end of an open link; `joined` once its welcome arrives.
pub fn joinLink(p: *Pairing, link: Link, secret: []const u8) !void {
    p.lock();
    defer p.unlock();
    if (p.role != .none) return error.AlreadyPairing;
    try attachTunnel(p, link, secret, p.now());
    p.role = .guest;
    p.state = .joining;
}

/// The guest's tunnel over `link`, its hello sent; the caller holds the lock.
pub fn attachTunnel(p: *Pairing, link: Link, secret: []const u8, now: i64) !void {
    var l = link;
    const hello = p.helloJson(secret) catch |e| {
        l.close(.linkLost);
        return e;
    };
    defer p.dropHello(hello);
    p.tunnel = Tunnel.create(p.gpa, link, hello, now) catch |e| {
        l.close(.linkLost);
        return e;
    };
    p.epoch += 1;
}

pub fn leave(p: *Pairing) void {
    p.lock();
    defer p.unlock();
    p.teardown(.leaving);
}

/// As host, leads every guest to `project_id` (null: an empty editor); `lead` false stops leading.
pub fn setFocus(p: *Pairing, lead: bool, project_id: ?[]const u8, project_name: []const u8) void {
    p.lock();
    defer p.unlock();
    const host = p.host orelse return;
    host.setFocus(lead, project_id, project_name) catch {};
}
