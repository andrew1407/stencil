//! What each guest may do (contracts/pair/pair-contract.md §6b): the host's user sets it for one guest,
//! that guest alone is told by an `access` event, and the responder refuses a viewer's writes; or the
//! host's user ends one guest's link alone (§5 `bye removed`). Twin: setAccess and remove of
//! browser/js/net/pair/host/guests.js.
const std = @import("std");
const config = @import("../config.zig");
const hostMod = @import("host.zig");
const responder = @import("responder.zig");

const VIEW = "{\"type\":\"access\",\"access\":\"view\"}";
const EDIT = "{\"type\":\"access\",\"access\":\"edit\"}";

/// The guest whose verification code is `code` may do `a`; the guest it reached, null when there is none.
pub fn set(h: *hostMod.Host, code: []const u8, a: config.Access) ?*hostMod.Guest {
    const g = byCode(h, code) orelse return null;
    if (g.access != a) hostMod.Host.send(g, if (a == .view) VIEW else EDIT);
    g.access = a;
    h.changed = true;
    return g;
}

/// Ends the link of the guest whose verification code is `code` alone with `removed`; the pairing and
/// every other guest go on. The guest it reached, null when there is none.
pub fn remove(h: *hostMod.Host, code: []const u8) ?*hostMod.Guest {
    const g = byCode(h, code) orelse return null;
    g.ep.close(.removed);
    h.changed = true;
    return g;
}

/// §4: whether the host keeps the body of the request `method` `path` opens — all but a viewer's
/// that could change nothing.
pub fn wanted(ctx: ?*anyopaque, method: []const u8, path: []const u8) bool {
    const g: *hostMod.Guest = @ptrCast(@alignCast(ctx.?));
    return g.own or g.access != .view or responder.viewerMay(method, path);
}

/// The one guest the status lists — welcomed, live, never the host's own — whose verification code
/// (§8) is `code`: a handle that stays its own while others join and leave. Null for none, and for two
/// that share it, so a command never reaches a guest its user did not mean.
fn byCode(h: *hostMod.Host, code: []const u8) ?*hostMod.Guest {
    var found: ?*hostMod.Guest = null;
    for (h.guests.items) |g| if (!g.own and g.welcomed and !g.ep.closed and g.has_verification and std.mem.eql(u8, &g.verification, code)) {
        if (found != null) return null;
        found = g;
    };
    return found;
}
