//! A pairing as the console shows it, copied out under the lock: role and state, the pair address,
//! the peer's name, each guest with its own verification code (§8) and access (§6b), this guest's
//! access, the open invites and how it ended. Twin: the `state` getter of browser/js/net/pair/controller.js.
const config = @import("../config.zig");
const addressMod = @import("../address.zig");
const pairing = @import("pairing.zig");
const hostMod = @import("../host/host.zig");

pub const Peer = struct {
    name_buf: config.NameBuf = undefined,
    name_len: usize = 0,
    verification: [config.verify_digits]u8 = undefined,
    has_verification: bool = false,
    access: config.Access = config.access_default,

    pub fn name(self: *const Peer) []const u8 {
        return self.name_buf[0..self.name_len];
    }
};

pub const Status = struct {
    role: pairing.Role = .none,
    state: pairing.State = .idle,
    end_code: config.Close = .leaving,
    epoch: u64 = 0,
    address_buf: addressMod.Buf = undefined,
    address_len: usize = 0,
    /// As guest, the host's name.
    peer_buf: config.NameBuf = undefined,
    peer_len: usize = 0,
    peers: [(config.Caps{}).maxGuests]Peer = undefined,
    peer_count: usize = 0,
    invites_open: usize = 0,
    /// As guest, what the host lets it do; anyone else is unlimited.
    access: config.Access = .edit,

    pub fn address(self: *const Status) []const u8 {
        return self.address_buf[0..self.address_len];
    }

    pub fn peerName(self: *const Status) []const u8 {
        return self.peer_buf[0..self.peer_len];
    }

    pub fn guests(self: *const Status) []const Peer {
        return self.peers[0..self.peer_count];
    }

    /// Whether the session's tunnel is ready for requests.
    pub fn connected(self: *const Status) bool {
        return self.state == .hosting or self.state == .joined;
    }
};

pub fn status(p: *pairing.Pairing) Status {
    p.lock();
    defer p.unlock();
    var s = Status{ .role = p.role, .state = p.state, .end_code = p.end_code, .epoch = p.epoch };
    if (p.tunnel) |t| if (t.welcomed) {
        @memcpy(s.address_buf[0..t.address().len], t.address());
        s.address_len = t.address().len;
        if (p.role == .guest) {
            @memcpy(s.peer_buf[0..t.peerName().len], t.peerName());
            s.peer_len = t.peerName().len;
            s.access = t.access;
        }
    };
    if (p.host) |h| for (h.guests.items) |g| {
        if (g.own or !g.welcomed or g.ep.closed or s.peer_count == s.peers.len) continue;
        s.peers[s.peer_count] = peerOf(g);
        s.peer_count += 1;
    };
    for (p.invites.items) |inv| {
        if (!inv.spent) s.invites_open += 1;
    }
    return s;
}

/// One guest as the console names it; the caller holds the lock.
pub fn peerOf(g: *const hostMod.Guest) Peer {
    var peer = Peer{ .verification = g.verification, .has_verification = g.has_verification, .access = g.access, .name_len = g.name().len };
    @memcpy(peer.name_buf[0..peer.name_len], g.name());
    return peer;
}

/// The ended state seen: the pairing is idle again and may host or join anew.
pub fn acknowledge(p: *pairing.Pairing) void {
    p.lock();
    defer p.unlock();
    if (p.state == .ended) p.state = .idle;
}
