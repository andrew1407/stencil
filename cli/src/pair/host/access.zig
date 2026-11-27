//! What each guest may do (contracts/pair/pair-contract.md §6b): the host's user sets it for one guest,
//! that guest alone is told by an `access` event, and the responder refuses a viewer's writes; or the
//! host's user ends one guest's link alone (§5 `bye removed`). Twin: setAccess and remove of
//! browser/js/net/pair/host/guests.js.
const config = @import("../config.zig");
const hostMod = @import("host.zig");
const responder = @import("responder.zig");

const VIEW = "{\"type\":\"access\",\"access\":\"view\"}";
const EDIT = "{\"type\":\"access\",\"access\":\"edit\"}";

/// Guest `n` (1-based, as the status lists them) may do `a`; false when there is no such guest.
pub fn set(h: *hostMod.Host, n: usize, a: config.Access) bool {
    const g = nth(h, n) orelse return false;
    if (g.access != a) hostMod.Host.send(g, if (a == .view) VIEW else EDIT);
    g.access = a;
    h.changed = true;
    return true;
}

/// Ends guest `n`'s link alone with `removed`; the pairing and every other guest go on. False when there is no such guest.
pub fn remove(h: *hostMod.Host, n: usize) bool {
    const g = nth(h, n) orelse return false;
    g.ep.close(.removed);
    h.changed = true;
    return true;
}

/// §4: whether the host keeps the body of the request `method` `path` opens — all but a viewer's
/// that could change nothing.
pub fn wanted(ctx: ?*anyopaque, method: []const u8, path: []const u8) bool {
    const g: *hostMod.Guest = @ptrCast(@alignCast(ctx.?));
    return g.own or g.access != .view or responder.viewerMay(method, path);
}

/// Guest `n`, 1-based, in the order the status lists them: welcomed, live, never the host's own.
fn nth(h: *hostMod.Host, n: usize) ?*hostMod.Guest {
    var i: usize = 0;
    for (h.guests.items) |g| if (!g.own and g.welcomed and !g.ep.closed) {
        i += 1;
        if (i == n) return g;
    };
    return null;
}
