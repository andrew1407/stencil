//! The host's user choosing what each guest may do (contracts/pair/pair-contract.md §6b): an open
//! invite's guest once let in, or a joined guest at any time. Twin: inviteHandle.js and setGuestAccess
//! of browser/js/net/pair/controller.js.
const config = @import("../config.zig");
const hostAccess = @import("../host/access.zig");
const Pairing = @import("pairing.zig").Pairing;

/// The newest open invite's guest gets `a` once let in.
pub fn inviteAccess(p: *Pairing, a: config.Access) void {
    p.lock();
    defer p.unlock();
    if (p.invites.items.len > 0) p.invites.items[p.invites.items.len - 1].access = a;
}

/// As host, guest `n` (as the status lists them) may do `a`; false when there is no such guest.
pub fn guestAccess(p: *Pairing, n: usize, a: config.Access) bool {
    p.lock();
    defer p.unlock();
    return hostAccess.set(p.host orelse return false, n, a);
}

/// As host, guest `n` (as the status lists them) leaves with `removed`; false when there is no such guest.
pub fn removeGuest(p: *Pairing, n: usize) bool {
    p.lock();
    defer p.unlock();
    return hostAccess.remove(p.host orelse return false, n);
}
