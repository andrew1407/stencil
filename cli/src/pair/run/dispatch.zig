//! The pump's two jobs, under the pairing's lock: route each inbox event to the endpoint or the
//! WebRTC hand-over its id names, and run every timer (pings, hello and request timeouts, gather
//! and open deadlines, an invite's time to live). Twin: the event wiring of controller.js.
const config = @import("../config.zig");
const inboxMod = @import("../link/inbox.zig");
const endpoint = @import("../link/endpoint.zig");
const rtc = @import("../link/rtc.zig");
const Link = @import("../link/link.zig").Link;
const ops = @import("ops.zig");
const pairing = @import("pairing.zig");

const Pairing = pairing.Pairing;

fn endpointFor(p: *Pairing, id: u32) ?*endpoint.Endpoint {
    if (p.tunnel) |t| if (t.ep.link.id == id) return &t.ep;
    if (p.host) |h| return h.endpointFor(id);
    return null;
}

pub fn event(p: *Pairing, ev: inboxMod.Event, now: i64) void {
    if (endpointFor(p, ev.id)) |ep| {
        switch (ev.kind) {
            .message => ep.receive(ev.bytes, now),
            .text => ep.close(.badFrame),
            .closed, .failed => ep.linkEnded(ev.code),
            .drained => ep.flush(),
            .channel => if (ep.link.body != .rtc or ep.link.body.rtc.dc != ev.dc) rtc.dropChannel(ev.dc),
            else => {},
        }
        return;
    }
    for (p.invites.items, 0..) |inv, i| if (inv.hs.id == ev.id) return inviteEvent(p, i, ev, now);
    if (p.answer) |a| if (a.hs.id == ev.id) return answerEvent(p, ev, now);
    if (ev.kind == .channel) rtc.dropChannel(ev.dc);
}

/// A link for an opened hand-over; the handshake lets go of its connection and channel.
fn linkOf(p: *Pairing, hs: anytype) Link {
    const l = Link{ .id = hs.id, .body = .{ .rtc = .{ .pc = hs.pc, .dc = hs.dc } }, .inbox = &p.inbox };
    hs.pc = -1;
    hs.dc = -1;
    return l;
}

fn inviteEvent(p: *Pairing, i: usize, ev: inboxMod.Event, now: i64) void {
    const inv = p.invites.items[i];
    switch (ev.kind) {
        .gathered => inv.hs.gathered(p.gpa),
        .failed, .closed, .text => dropInvite(p, i),
        .open, .message => {
            if (!inv.spent or inv.hs.dc < 0) return;
            const host = p.host orelse return dropInvite(p, i);
            const guest = host.addLink(linkOf(p, &inv.hs), inv.secret(), false, now) catch null;
            if (guest) |g| {
                g.verification = inv.verification;
                g.access = inv.access;
                g.has_verification = inv.has_verification;
                if (ev.kind == .message) g.ep.receive(ev.bytes, now);
            }
            dropInvite(p, i);
        },
        else => {},
    }
}

pub fn dropInvite(p: *Pairing, i: usize) void {
    p.invites.orderedRemove(i).destroy(p.gpa);
    p.epoch += 1;
}

fn answerEvent(p: *Pairing, ev: inboxMod.Event, now: i64) void {
    const a = p.answer.?;
    switch (ev.kind) {
        .gathered => a.hs.gathered(p.gpa),
        // One channel is the link (§2); a second the host opens is deleted, never held.
        .channel => if (a.hs.dc < 0) {
            a.hs.dc = ev.dc;
        } else if (a.hs.dc != ev.dc) rtc.dropChannel(ev.dc),
        .failed, .closed, .text => if (a.hs.sdp != null) p.teardown(.linkLost) else {
            a.hs.failed = true;
        },
        .open, .message => {
            if (a.hs.dc < 0) a.hs.dc = ev.dc;
            if (a.hs.dc < 0 or (ev.kind == .open and ev.dc != a.hs.dc)) return;
            ops.attachTunnel(p, linkOf(p, &a.hs), a.secret_buf[0..a.secret_len], now) catch return p.teardown(.linkLost);
            const t = p.tunnel.?;
            a.destroy(p.gpa);
            p.answer = null;
            if (ev.kind == .message) t.ep.receive(ev.bytes, now);
        },
        else => {},
    }
}

pub fn tick(p: *Pairing, now: i64) void {
    if (p.host) |h| {
        h.tick(now);
        h.reap();
        if (h.changed) {
            h.changed = false;
            p.epoch += 1;
        }
    }
    if (p.tunnel) |t| {
        t.tick(now);
        if (t.welcomed and p.state == .joining) {
            p.state = .joined;
            p.epoch += 1;
        }
        if (t.ep.closed) return p.teardown(t.ep.close_code);
    }
    const ttl = (config.Timing{}).inviteTtlMs;
    var i: usize = 0;
    while (i < p.invites.items.len) {
        const inv = p.invites.items[i];
        if (inv.hs.sdp == null and now > inv.hs.gather_deadline) inv.hs.gathered(p.gpa);
        const stale = if (inv.spent) now > inv.hs.open_deadline else now > inv.created + ttl;
        if (stale) dropInvite(p, i) else i += 1;
    }
    if (p.answer) |a| {
        if (a.hs.sdp == null and now > a.hs.gather_deadline) a.hs.gathered(p.gpa);
        if (now > a.hs.open_deadline) p.teardown(.linkLost);
    }
}
