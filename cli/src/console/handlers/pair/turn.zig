//! `/pair turn`: the TURN relay's login (contracts/pair/pair-contract.md §8), a session secret held
//! in process memory only, its password asked for with nothing echoed and never printed; zeroed on
//! `/pair turn off`, after `turn.sessionTtlMinutes` and when the console exits; the address and
//! username go with it. Twin: browser/js/net/pair/controller.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const ice = @import("../../../pair/link/ice.zig");
const logo = @import("../../../app/logo.zig");
const msg = @import("../../../app/messages.zig");
const commands = @import("../../commands.zig");
const key = @import("../../llm/key.zig");
const Session = @import("../../session.zig").Session;
const PairState = @import("state.zig").PairState;

/// What the scrollback and the history keep of a line that typed a password after the username.
pub const masked_echo = "/pair turn ••••••••";
pub const masked_history = "/pair turn";

pub const ttl_ms: i64 = pair.config.turn_session_ttl_minutes * std.time.ms_per_min;

/// One held login; every slice is the allocator's, zeroed before it is freed.
pub const Login = struct {
    gpa: ?std.mem.Allocator = null,
    url: []u8 = &.{},
    username: []u8 = &.{},
    password: []u8 = &.{},
    /// Wall-clock ms the login is dropped at.
    expires_ms: i64 = 0,

    pub fn init(gpa: std.mem.Allocator, url: []const u8, username: []const u8, password: []const u8, now_ms: i64) !Login {
        const u = try gpa.dupe(u8, url);
        errdefer gpa.free(u);
        const n = try gpa.dupe(u8, username);
        errdefer gpa.free(n);
        return .{ .gpa = gpa, .url = u, .username = n, .password = try gpa.dupe(u8, password), .expires_ms = now_ms + ttl_ms };
    }

    pub fn held(self: *const Login) bool {
        return self.url.len != 0;
    }

    pub fn forget(self: *Login) void {
        const gpa = self.gpa orelse return;
        for ([_][]u8{ self.url, self.username, self.password }) |s| {
            std.crypto.secureZero(u8, s);
            gpa.free(s);
        }
        self.* = .{};
    }
};

/// True for `/pair turn <address> <username> <more>`: a password typed on the line, masked and refused.
pub fn typesPassword(line: []const u8) bool {
    const cmd = commands.parseCommand(line);
    if (commands.verbOf(cmd.word) != .pair) return false;
    var it = std.mem.tokenizeAny(u8, cmd.arg, " \t");
    if (!std.ascii.eqlIgnoreCase(it.next() orelse "", "turn")) return false;
    _ = it.next() orelse return false;
    _ = it.next() orelse return false;
    return it.next() != null;
}

/// A login whose time is up is dropped and said so; true when it went.
pub fn dropExpired(session: *Session, io: std.Io) bool {
    const s = &session.pair;
    if (!s.turn.held() or key.nowMs(io) < s.turn.expires_ms) return false;
    _ = s.forgetTurn();
    logo.note(msg.pair_turn_expired, .{});
    return true;
}

pub fn doTurn(session: *Session, io: std.Io, arg: []const u8) void {
    const s = &session.pair;
    var it = std.mem.tokenizeAny(u8, arg, " \t");
    const first = it.next() orelse return show(s);
    if (std.ascii.eqlIgnoreCase(first, "off")) {
        if (it.next() != null) return logo.err(msg.pair_usage, .{});
        return logo.print("{s}", .{if (s.forgetTurn()) msg.pair_turn_forgotten else msg.pair_turn_none});
    }
    const username = it.next() orelse return logo.err(msg.pair_usage, .{});
    if (it.next() != null) return logo.err(msg.pair_turn_inline, .{});
    if (!pair.config.isTurnAddress(first) or first.len > 200) return logo.err(msg.pair_turn_bad_address, .{});
    if (!printable(username) or username.len > ice.max_login_bytes) return logo.err(msg.pair_usage, .{});
    const read = session.secret_fn orelse return logo.err(msg.pair_turn_no_reader, .{});
    var buf: [ice.max_login_bytes + 1]u8 = undefined;
    defer std.crypto.secureZero(u8, &buf);
    const n = read(session.secret_ctx, msg.pair_turn_question, &buf) orelse 0;
    const password = std.mem.trim(u8, buf[0..n], " \t\r\n");
    if (password.len == 0) return logo.print(msg.pair_turn_no_password, .{});
    if (password.len > ice.max_login_bytes) return logo.err(msg.pair_turn_too_long, .{ice.max_login_bytes});
    s.holdTurn(Login.init(session.gpa, first, username, password, key.nowMs(io)) catch |e| return logo.err(msg.pair_failed, .{@errorName(e)}));
    show(s);
}

fn show(s: *const PairState) void {
    if (!s.turn.held()) return logo.print(msg.pair_turn_none, .{});
    var cb: key.ClockBuf = undefined;
    logo.print(msg.pair_turn_state, .{ s.turn.url, s.turn.username, key.clock(s.turn.expires_ms, &cb) });
}

fn printable(s: []const u8) bool {
    for (s) |c| if (c < 0x20 or c == 0x7f) return false;
    return s.len != 0;
}

const testing = std.testing;

test "typesPassword: only a third word after /pair turn is a typed password" {
    try testing.expect(typesPassword("/pair turn turn:relay.example.org ann s3cret"));
    try testing.expect(typesPassword(" pair TURN turn:h ann s3cret more"));
    try testing.expect(!typesPassword("/pair turn turn:relay.example.org ann"));
    try testing.expect(!typesPassword("/pair turn off"));
    try testing.expect(!typesPassword("/pair turn"));
    try testing.expect(!typesPassword("/pair join a b c"));
    try testing.expect(!typesPassword("/llm turn a b c"));
}

test "a forgotten login frees and zeroes every part" {
    var l = try Login.init(testing.allocator, "turn:h:3478", "ann", "s3cret", 1000);
    try testing.expect(l.held());
    try testing.expectEqual(1000 + ttl_ms, l.expires_ms);
    l.forget();
    try testing.expect(!l.held());
    l.forget();
}
