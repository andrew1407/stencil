//! The pairing at each prompt boundary (contracts/pair/pair-contract.md §5, §6a, §7): a guest's join
//! becomes a server connection, the host's focus is followed, the host's guests come and go, and
//! an ended pairing drops the guest's picture of the host's work. Twin: follow.js, session.js `leave`.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const logo = @import("../../../app/logo.zig");
const msg = @import("../../../app/messages.zig");
const inert = @import("../../render/inert.zig");
const ui = @import("../../ui.zig");
const Session = @import("../../session.zig").Session;
const projects = @import("../projects.zig");
const share = @import("share.zig");
const turn = @import("turn.zig");
const chat = @import("chat.zig");
const guestTurn = @import("guestTurn.zig");

/// True when it printed something, so the caller repaints the prompt.
pub fn poll(session: *Session, io: std.Io) bool {
    const expired = turn.dropExpired(session, io);
    const p = session.pair.pairing orelse return expired;
    const st = p.status();
    var printed = expired;
    if (st.connected()) session.pair.setAddress(st.address());
    if (st.epoch != session.pair.epoch) {
        session.pair.epoch = st.epoch;
        printed = changed(session, p, &st);
    }
    if (st.state == .joined and !session.pair.joined_seen) printed = arrived(session, io, &st) or printed;
    if (st.state == .joined and session.pair.joined_seen and st.access != session.pair.access_seen) {
        session.pair.access_seen = st.access;
        logo.print(msg.pair_access_now, .{ st.peerName(), roleLine(st.access) });
        printed = true;
    }
    switch (st.state) {
        .joined => if (session.pair.joined_seen) {
            printed = chat.showHost(session) or printed;
            printed = follow(session, &st) or printed;
        },
        .hosting => {
            share.redrawRecoloured(session, p);
            share.lead(session, p);
            printed = guestTurn.answer(session, io, p) or printed;
        },
        else => {},
    }
    return printed;
}

/// As guest, the welcome came: the tunnel becomes a server connection. Until a client holds the
/// address this runs again at a boundary once its back-off has passed — `retry.firstMs` after the
/// first failure, doubling to `retry.maxMs` (§5) — its failure said once.
fn arrived(session: *Session, io: std.Io, st: *const pair.Status) bool {
    const s = &session.pair;
    if (std.Io.Clock.now(.awake, io).toMilliseconds() < s.retry_at) return false;
    _ = share.connectTo(session, io, st.address()) catch |e| {
        s.retry_ms = if (s.retry_ms == 0) pair.config.retry_first_ms else @min(2 * s.retry_ms, pair.config.retry_max_ms);
        s.retry_at = std.Io.Clock.now(.awake, io).toMilliseconds() + s.retry_ms;
        if (session.pair.connect_failed) return false;
        session.pair.connect_failed = true;
        logo.err(msg.pair_failed, .{@errorName(e)});
        return true;
    };
    session.pair.joined_seen = true;
    session.pair.access_seen = st.access;
    logo.print(msg.pair_joined, .{ st.peerName(), roleLine(st.access), session.pair.verification[0..session.pair.verification_len] });
    return true;
}

fn changed(session: *Session, p: *pair.Pairing, st: *const pair.Status) bool {
    switch (st.state) {
        .ended => {
            ended(session, st.end_code);
            pair.acknowledge(p);
            session.pair.fresh();
            return true;
        },
        .hosting => {
            const n = st.guests().len;
            defer session.pair.peers_seen = n;
            if (n > session.pair.peers_seen) {
                for (st.guests()[session.pair.peers_seen..]) |*g| logo.print(msg.pair_guest_joined, .{ g.name(), roleOf(g.access), if (g.has_verification) &g.verification else "—" });
                return true;
            }
            if (n < session.pair.peers_seen) {
                logo.print(msg.pair_guest_left, .{n});
                return true;
            }
        },
        else => {},
    }
    return false;
}

/// The pairing is over: its connection goes, a guest's picture of its host's project clears as a
/// focus to null clears it (§7), and anything else the session holds stays, unlinked.
fn ended(session: *Session, code: pair.config.Close) void {
    const address = session.pair.address();
    var cleared = false;
    if (address.len != 0) {
        if (share.onHost(session, address)) {
            cleared = session.pair.joined_seen and session.hasImage();
            if (cleared) session.clearAll();
            session.clearRemote();
            session.sync = false;
        }
        _ = session.dropServer(address);
    }
    session.pair.address_len = 0;
    const why = reason(code, session.pair.left_here);
    if (session.pair.joining and !session.pair.joined_seen and !session.pair.left_here)
        return logo.err(msg.pair_join_failed, .{ session.pair.hostName(), why });
    if (!cleared) return logo.print(msg.pair_ended, .{why});
    ui.redraw(session);
    logo.print(msg.pair_ended_cleared, .{why});
}

/// Why a pairing ended, in the words the browser's and the desktop's toasts use (ui/pair/peers.js ENDED).
fn reason(code: pair.config.Close, here: bool) []const u8 {
    return switch (code) {
        .leaving => if (here) "you left" else "the other side left",
        .removed => "the host removed you",
        .refused => "the host said no",
        .badSecret => "the invite did not match",
        .idle => "the other side went quiet",
        .linkLost => "the connection dropped",
        .tooManyGuests => "the host is full",
        else => @tagName(code),
    };
}

pub fn roleOf(a: pair.config.Access) []const u8 {
    return if (a == .view) "a viewer" else "an editor";
}

/// A guest's own access, said with what a viewer cannot do (§6b).
fn roleLine(a: pair.config.Access) []const u8 {
    return if (a == .view) "a viewer — its projects are read-only here" else "an editor";
}

/// As guest: the host's editor moved; the first move asks first when this session holds a
/// picture of its own, every later one is followed.
fn follow(session: *Session, st: *const pair.Status) bool {
    const address = st.address();
    var f = pair.exchange.takeFocus(session.gpa, address) orelse return false;
    defer f.deinit(session.gpa);
    const on_host = share.onHost(session, address);
    const first = !session.pair.asked;
    session.pair.asked = true;
    const id = f.project_id orelse {
        if (!on_host or !session.hasImage()) return false;
        session.clearAll();
        session.clearRemote();
        ui.redraw(session);
        return true;
    };
    if (on_host and std.mem.eql(u8, session.remote_id.?, id)) return false;
    if (first and !on_host and session.hasImage()) {
        var qb: [512]u8 = undefined;
        var nb: inert.Buf = undefined;
        var pb: inert.Buf = undefined;
        const q = std.fmt.bufPrint(&qb, msg.pair_follow_ask, .{ inert.name(&pb, st.peerName()), inert.name(&nb, f.name) }) catch return false;
        const yes = if (session.confirm_fn) |ask| ask(session.confirm_ctx, q) else false;
        if (!yes) {
            logo.print(msg.pair_follow_kept, .{});
            return true;
        }
    }
    const client = session.findServer(address) orelse return false;
    session.sync = true;
    projects.fetchFrom(session, client, id) catch |e| logo.err(msg.pair_failed, .{@errorName(e)});
    return true;
}
