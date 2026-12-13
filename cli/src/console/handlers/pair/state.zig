//! The console's hold on a pairing (contracts/pair/pair-contract.md §5, §6a): the one pairing the
//! session drives, what the prompt boundary last saw of it, whether the host leads its guests,
//! the STUN address, the TURN login and the name this machine gives itself.
//! Twin: browser/js/net/pair/controller.js.
const std = @import("std");
const builtin = @import("builtin");
const pair = @import("../../../pair/pair.zig");
const child = @import("../../../safety/child.zig");
const turn = @import("turn.zig");
const Saved = @import("pictures.zig").Saved;

pub const PairState = struct {
    pairing: ?*pair.Pairing = null,
    /// The pairing's epoch the boundary last acted on.
    epoch: u64 = 0,
    peers_seen: usize = 0,
    /// As host, lead the guests' editors (§6a); on unless the user turned it off.
    lead: bool = true,
    /// As guest, whether the first focus of this pairing has been asked about.
    asked: bool = false,
    /// As guest, a client holds the host's address; and whether a failure to get one was said.
    joined_seen: bool = false,
    connect_failed: bool = false,
    /// As guest, the clock's ms before which a failed connection is not tried again, and the wait that set it (§5 `retry.*`).
    retry_at: i64 = 0,
    retry_ms: i64 = 0,
    /// As guest, the access last said (§6b), so a change by the host is said once.
    access_seen: pair.config.Access = .edit,
    /// A join this console started, and the host its invite named: a failed one says whom.
    joining: bool = false,
    host_buf: pair.config.NameBuf = undefined,
    host_len: usize = 0,
    /// This console's own '/pair leave' ended it.
    left_here: bool = false,
    /// As guest, the code shown with the answer, repeated once joined (§8).
    verification: [pair.config.verify_digits]u8 = undefined,
    verification_len: usize = 0,
    /// What the host last led its guests to: `led_len` bytes of an id, 0 for none, null for unsent.
    led_buf: [128]u8 = undefined,
    led_len: ?usize = null,
    /// The pair address while the session is paired, for the cleanup once it ends.
    address_buf: [64]u8 = undefined,
    address_len: usize = 0,
    /// As host, which picture the shared project holds (`share.markOf`), so a new one replaces it.
    shared_mark: u64 = 0,
    /// As host, the picture whose share last failed, 0 for none.
    failed_mark: u64 = 0,
    /// As host, share the assistant chat (§6c), off until the user turns it on; the transcript's last id
    /// and the answer still coming (0: none). As guest, whether the host's chat stands in for this one's.
    chat_share: bool = false,
    chat_seq: u32 = 0,
    chat_pending: u32 = 0,
    chat_shown: bool = false,
    /// As guest, whether the host's assistant answers (null until it says).
    chat_ready: ?bool = null,
    /// Whether a guest asked this turn, its link and name, and why its plan may change nothing (empty when it may).
    turn_guest: bool = false,
    turn_link: u32 = 0,
    turn_by_buf: pair.config.NameBuf = undefined,
    turn_by_len: usize = 0,
    refuse_buf: [512]u8 = undefined,
    refuse_len: usize = 0,
    /// A guest's pictures while its message is answered (its post's), the settled answer's id and the
    /// pictures it wrote (owned), and where a guest saves the host's pictures (null: the working directory).
    turn_pictures: []const pair.chat.Picture = &.{},
    chat_answered: u32 = 0,
    results: std.ArrayList(pair.chat.Picture) = .empty,
    chat_dir: ?std.Io.Dir = null,
    saved: Saved = .{},
    stun_buf: [200]u8 = undefined,
    stun_len: usize = 0,
    turn: turn.Login = .{},

    /// The pairing goes first, so nothing still borrows the login when it is zeroed.
    pub fn deinit(self: *PairState, gpa: std.mem.Allocator) void {
        if (self.pairing) |p| p.destroy();
        self.pairing = null;
        self.turn.forget();
        self.dropResults(gpa);
        self.results.deinit(gpa);
        self.saved.deinit(gpa);
    }

    pub fn dropResults(self: *PairState, gpa: std.mem.Allocator) void {
        for (self.results.items) |r| gpa.free(r.bytes);
        self.results.clearRetainingCapacity();
    }

    pub fn address(self: *const PairState) []const u8 {
        return self.address_buf[0..self.address_len];
    }

    pub fn hostName(self: *const PairState) []const u8 {
        return if (self.host_len == 0) "the host" else self.host_buf[0..self.host_len];
    }

    pub fn setHost(self: *PairState, n: []const u8) void {
        self.host_len = @min(n.len, self.host_buf.len);
        @memcpy(self.host_buf[0..self.host_len], n[0..self.host_len]);
    }

    pub fn setAddress(self: *PairState, a: []const u8) void {
        self.address_len = @min(a.len, self.address_buf.len);
        @memcpy(self.address_buf[0..self.address_len], a[0..self.address_len]);
    }

    /// Whether leading to `id` (null: an empty editor) differs from what was last sent; records it.
    pub fn leadChanged(self: *PairState, id: ?[]const u8) bool {
        const want = id orelse "";
        if (self.led_len) |n| if (std.mem.eql(u8, self.led_buf[0..n], want)) return false;
        const n = @min(want.len, self.led_buf.len);
        @memcpy(self.led_buf[0..n], want[0..n]);
        self.led_len = n;
        return true;
    }

    pub fn stun(self: *const PairState) []const u8 {
        return self.stun_buf[0..self.stun_len];
    }

    /// What the next invite or answer gathers with, borrowing the STUN address and the login.
    pub fn options(self: *const PairState) pair.Options {
        return .{ .stun = self.stun(), .turn = self.turn.url, .turn_username = self.turn.username, .turn_password = self.turn.password };
    }

    pub fn applyOptions(self: *PairState) void {
        if (self.pairing) |p| p.setOptions(self.options());
    }

    /// Holds `login` in place of the old one, which is zeroed once the pairing has let go of it.
    pub fn holdTurn(self: *PairState, login: turn.Login) void {
        var old = self.turn;
        self.turn = login;
        self.applyOptions();
        old.forget();
    }

    /// True when there was a login to forget.
    pub fn forgetTurn(self: *PairState) bool {
        const had = self.turn.held();
        self.holdTurn(.{});
        return had;
    }

    /// The session's pairing, made on first use; null when it cannot start.
    pub fn get(self: *PairState, gpa: std.mem.Allocator, io: std.Io) ?*pair.Pairing {
        if (self.pairing) |p| return p;
        var nb: [256]u8 = undefined;
        self.pairing = pair.Pairing.create(gpa, io, deviceName(&nb), self.options()) catch return null;
        return self.pairing;
    }

    /// A new pairing's boundary starts from nothing seen.
    pub fn fresh(self: *PairState) void {
        self.peers_seen = 0;
        self.asked = false;
        self.joined_seen = false;
        self.connect_failed = false;
        self.retry_at = 0;
        self.retry_ms = 0;
        self.joining = false;
        self.host_len = 0;
        self.left_here = false;
        self.verification_len = 0;
        self.led_len = null;
        self.failed_mark = 0;
        self.chat_share = false;
        self.chat_shown = false;
        self.chat_ready = null;
        self.chat_pending = 0;
        if (self.pairing) |p| self.epoch = p.status().epoch;
    }
};

/// What this machine calls itself to a peer (§5): its host name's first label, so no `.local` or
/// other domain; Windows names it by `COMPUTERNAME`. None, or `localhost`, is "Stencil CLI".
pub fn deviceName(buf: *[256]u8) []const u8 {
    if (builtin.os.tag == .windows) return bareName(buf, child.parentVar("COMPUTERNAME") orelse "");
    var hb: [std.posix.HOST_NAME_MAX]u8 = undefined;
    return bareName(buf, std.posix.gethostname(&hb) catch "");
}

pub fn bareName(buf: *[256]u8, host: []const u8) []const u8 {
    const label = std.mem.trim(u8, host[0 .. std.mem.indexOfScalar(u8, host, '.') orelse host.len], " ");
    if (label.len == 0 or label.len > buf.len or std.ascii.eqlIgnoreCase(label, "localhost")) return "Stencil CLI";
    @memcpy(buf[0..label.len], label);
    return buf[0..label.len];
}

test "the host's name is kept whole: 64 characters, not 64 bytes" {
    var s: PairState = .{};
    var name: [2 * 64]u8 = undefined;
    for (0..64) |i| @memcpy(name[2 * i ..][0..2], "é");
    s.setHost(&name);
    try std.testing.expectEqualStrings(&name, s.hostName());
}

test "a host name loses its domain, and localhost or none names no device" {
    var buf: [256]u8 = undefined;
    try std.testing.expectEqualStrings("Andrews-MacBook-Pro", bareName(&buf, "Andrews-MacBook-Pro.local"));
    try std.testing.expectEqualStrings("build-07", bareName(&buf, "build-07.corp.example.com"));
    try std.testing.expectEqualStrings("DESKTOP-4F2K9QL", bareName(&buf, "DESKTOP-4F2K9QL"));
    try std.testing.expectEqualStrings("Stencil CLI", bareName(&buf, "localhost.localdomain"));
    try std.testing.expectEqualStrings("Stencil CLI", bareName(&buf, ""));
}
