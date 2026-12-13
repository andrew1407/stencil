//! The host's user choosing who is let in and what each guest may do (contracts/pair/pair-contract.md
//! §6b): an open invite's guest once let in, or a joined guest at any time, each named by its
//! verification code (§8). Twin: inviteHandle.js and setGuestAccess of browser/js/net/pair/controller.js.
const config = @import("../config.zig");
const hostAccess = @import("../host/access.zig");
const Link = @import("../link/link.zig").Link;
const Pairing = @import("pairing.zig").Pairing;
const status = @import("status.zig");

/// The newest open invite's guest gets `a` once let in.
pub fn inviteAccess(p: *Pairing, a: config.Access) void {
    p.lock();
    defer p.unlock();
    if (p.invites.items.len > 0) p.invites.items[p.invites.items.len - 1].access = a;
}

/// As host, the guest whose verification code is `code` may do `a`; who that was, null when no one
/// guest has it.
pub fn guestAccess(p: *Pairing, code: []const u8, a: config.Access) ?status.Peer {
    p.lock();
    defer p.unlock();
    return status.peerOf(hostAccess.set(p.host orelse return null, code, a) orelse return null);
}

/// As host, the guest whose verification code is `code` leaves with `removed`; who that was, null
/// when no one guest has it.
pub fn removeGuest(p: *Pairing, code: []const u8) ?status.Peer {
    p.lock();
    defer p.unlock();
    return status.peerOf(hostAccess.remove(p.host orelse return null, code) orelse return null);
}

/// As host, lets in an open link whose hello must carry `secret` (an accepted invite's), its guest
/// shown and addressed by `verification` (§8) as an invite's guest is.
pub fn admitLink(p: *Pairing, link: Link, secret: []const u8, verification: *const [config.verify_digits]u8) !void {
    p.lock();
    defer p.unlock();
    const host = p.host orelse return error.NotHosting;
    const g = (try host.addLink(link, secret, false, p.now())) orelse return error.NoRoom;
    g.verification = verification.*;
    g.has_verification = true;
}
