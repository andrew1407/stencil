//! `/pair`: host this session's picture, make an invite code, accept a guest's answer, join a host
//! from its invite, show the pairing, lead or stop leading guests, set a STUN address or a TURN
//! login (turn.zig), set or end one guest's access or link, leave (contracts/pair/pair-contract.md §5,
//! §6a, §6b, §8). Twin: browser/js/ui/pair/.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const logo = @import("../../../app/logo.zig");
const msg = @import("../../../app/messages.zig");
const Session = @import("../../session.zig").Session;
const share = @import("share.zig");
const boundary = @import("boundary.zig");
const turn = @import("turn.zig");
const chat = @import("chat.zig");

fn report(e: anyerror) void {
    if (e == error.PairingUnavailable) return logo.err(msg.pair_unavailable, .{});
    if (e == error.InviteOpen) return logo.err(msg.pair_invite_open, .{});
    for (pair.codes.reasons) |r| if (std.mem.eql(u8, r, @errorName(e))) return logo.err(msg.pair_code_invalid, .{r});
    logo.err(msg.pair_failed, .{@errorName(e)});
}

pub fn doPair(session: *Session, io: std.Io, arg: []const u8) void {
    _ = turn.dropExpired(session, io);
    var it = std.mem.tokenizeAny(u8, arg, " \t");
    const sub = it.next() orelse return status(session);
    const rest = std.mem.trim(u8, it.rest(), " \t\r\n");
    const eq = std.ascii.eqlIgnoreCase;
    if (eq(sub, "status")) return status(session);
    if (eq(sub, "lead")) return lead(session, rest);
    if (eq(sub, "chat")) return chat.doChat(session, rest);
    if (eq(sub, "stun")) return stun(session, rest);
    if (eq(sub, "turn")) return turn.doTurn(session, io, rest);
    if (eq(sub, "access")) return access(session, rest);
    if (eq(sub, "remove")) return remove(session, rest);
    if (eq(sub, "leave")) {
        const p = session.pair.pairing orelse return logo.err(msg.pair_not_pairing, .{});
        const st = p.status();
        if (st.connected()) session.pair.setAddress(st.address());
        session.pair.left_here = true;
        p.leave();
        _ = boundary.poll(session, io);
        return;
    }
    const run = if (eq(sub, "host")) host(session, io) else if (eq(sub, "invite")) invite(session, io, rest) else if (eq(sub, "accept")) accept(session, rest) else if (eq(sub, "join")) join(session, io, rest) else return logo.err(msg.pair_usage, .{});
    run catch |e| report(e);
}

/// The session's pairing, made on first use: only `host`, `invite` and `join` start one.
fn started(session: *Session, io: std.Io) !*pair.Pairing {
    return session.pair.get(session.gpa, io) orelse error.TooManyPairings;
}

fn host(session: *Session, io: std.Io) !void {
    const p = try started(session, io);
    if (p.status().role != .none) return error.AlreadyPairing;
    session.pair.fresh();
    try p.startHosting();
    session.pair.setAddress(p.status().address());
    try share.connectOwn(session, io, p);
    logo.print(msg.pair_hosting, .{p.name()});
    share.lead(session, p);
}

// A word, `view` or `edit`, is what that invite's guest may do once let in (§6b); none is `access.default`.
fn invite(session: *Session, io: std.Io, word: []const u8) !void {
    const a = if (word.len == 0) pair.config.access_default else std.meta.stringToEnum(pair.config.Access, word) orelse return logo.err(msg.pair_usage, .{});
    const p = try started(session, io);
    if (p.status().role == .none) try host(session, io);
    const code = try p.invite();
    defer session.gpa.free(code);
    p.inviteAccess(a);
    logo.print(msg.pair_invite_code, .{code});
    if (a == .view) logo.print(msg.pair_invite_viewer, .{});
}

// A guest is named by its verification code (§8), which stays its own while others join and leave.
fn guestCode(word: []const u8) ?[]const u8 {
    if (word.len != pair.config.verify_digits) return null;
    for (word) |c| if (!std.ascii.isDigit(c)) return null;
    return word;
}

// `/pair access <verification code> view|edit`: what that guest may do from now on (§6b).
fn access(session: *Session, arg: []const u8) void {
    var it = std.mem.tokenizeAny(u8, arg, " \t");
    const code = guestCode(it.next() orelse "") orelse return logo.err(msg.pair_usage, .{});
    const a = std.meta.stringToEnum(pair.config.Access, it.next() orelse "") orelse return logo.err(msg.pair_usage, .{});
    const p = session.pair.pairing orelse return logo.err(msg.pair_not_pairing, .{});
    const g = p.guestAccess(code, a) orelse return logo.err(msg.pair_no_such_guest, .{code});
    logo.print(msg.pair_access_set, .{ g.name(), code, boundary.roleOf(a) });
}

// `/pair remove <verification code>`: that guest leaves alone (§5 `bye removed`); the others stay.
fn remove(session: *Session, arg: []const u8) void {
    const code = guestCode(std.mem.trim(u8, arg, " \t")) orelse return logo.err(msg.pair_usage, .{});
    const p = session.pair.pairing orelse return logo.err(msg.pair_not_pairing, .{});
    const g = p.removeGuest(code) orelse return logo.err(msg.pair_no_such_guest, .{code});
    // Said here with its name, so the boundary's count does not say it again.
    session.pair.peers_seen = p.status().guests().len;
    logo.print(msg.pair_guest_removed, .{ g.name(), session.pair.peers_seen });
}

fn accept(session: *Session, code: []const u8) !void {
    if (code.len == 0) return logo.err(msg.pair_usage, .{});
    const p = session.pair.pairing orelse return logo.err(msg.pair_not_pairing, .{});
    var out: pair.Accepted = .{};
    try p.accept(code, &out);
    logo.print(msg.pair_accepted, .{ out.peer(), out.verification[0..out.verification_len] });
}

// The code is judged before anything is reset or started, so a bad join leaves a pairing as it was.
fn join(session: *Session, io: std.Io, code: []const u8) !void {
    if (code.len == 0) return logo.err(msg.pair_usage, .{});
    if (session.pair.pairing) |held| if (held.status().role != .none) return error.AlreadyPairing;
    var offer = try pair.codes.decode(session.gpa, .offer, code);
    defer offer.deinit(session.gpa);
    if (!pair.rtc.enabled) return error.PairingUnavailable;
    const p = try started(session, io);
    session.pair.fresh();
    var out: pair.Joined = .{};
    try p.joinOffer(&offer, &out);
    defer session.gpa.free(out.code);
    session.pair.verification = out.verification;
    session.pair.verification_len = out.verification_len;
    session.pair.joining = true;
    session.pair.setHost(out.hostName());
    logo.print(msg.pair_answer_code, .{ out.hostName(), out.verification[0..out.verification_len], out.code });
}

fn status(session: *Session) void {
    const p = session.pair.pairing orelse return logo.print(msg.pair_status_idle, .{});
    const st = p.status();
    switch (st.state) {
        .idle, .ended => logo.print(msg.pair_status_idle, .{}),
        .joining => logo.print(msg.pair_status_joining, .{}),
        .joined => logo.print(msg.pair_status_joined, .{ st.peerName(), if (st.access == .view) "viewer" else "editor" }),
        .hosting => {
            logo.print(msg.pair_status_host, .{ p.name(), st.guests().len, st.invites_open, if (session.pair.lead) "on" else "off" });
            for (st.guests()) |*g| logo.print(msg.pair_status_guest_row, .{ g.name(), if (g.access == .view) "viewer" else "editor", if (g.has_verification) &g.verification else "—" });
        },
    }
}

fn lead(session: *Session, arg: []const u8) void {
    if (std.ascii.eqlIgnoreCase(arg, "on")) session.pair.lead = true else if (std.ascii.eqlIgnoreCase(arg, "off")) session.pair.lead = false else if (arg.len != 0) return logo.err(msg.pair_usage, .{});
    logo.print(msg.pair_lead_state, .{if (session.pair.lead) "on" else "off"});
    session.pair.failed_mark = 0;
    if (session.pair.pairing) |p| share.lead(session, p);
}

fn stun(session: *Session, arg: []const u8) void {
    const s = &session.pair;
    if (arg.len != 0) {
        const off = std.ascii.eqlIgnoreCase(arg, "off");
        if (!off and (!pair.config.isStunAddress(arg) or arg.len > s.stun_buf.len)) return logo.err(msg.pair_usage, .{});
        s.stun_len = if (off) 0 else arg.len;
        if (!off) @memcpy(s.stun_buf[0..arg.len], arg);
        s.applyOptions();
    }
    logo.print(msg.pair_stun_state, .{if (s.stun_len == 0) "none" else s.stun()});
}
