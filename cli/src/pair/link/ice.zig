//! The ICE servers a handshake hands libdatachannel (contracts/pair/pair-contract.md §8): the STUN
//! address as typed, and the TURN relay as `turn:<user>:<password>@<host>[:<port>]`, the one form its
//! C API takes, each login part percent-encoded; built on the caller's stack and zeroed after use.
//! Desktop twin: desktop/src/net/pair/rtc/RtcHandshake.cpp over the C++ API.
const std = @import("std");

/// The longest login part held; percent-encoding can triple it.
pub const max_login_bytes: usize = 512;

pub const Servers = struct {
    stun_z: [256:0]u8 = undefined,
    turn_z: [3 * 2 * max_login_bytes + 256:0]u8 = undefined,
    list: [2]?[*:0]const u8 = .{ null, null },
    count: usize = 0,

    /// Fills `list`; `self` must not move until it is zeroed. Empty `stun` or `turn` adds none.
    pub fn build(self: *Servers, stun: []const u8, turn: []const u8, user: []const u8, password: []const u8) !void {
        self.count = 0;
        if (stun.len != 0) self.add(try copyZ(&self.stun_z, stun));
        if (turn.len != 0) self.add(try turnUrl(&self.turn_z, turn, user, password));
    }

    fn add(self: *Servers, z: [*:0]const u8) void {
        self.list[self.count] = z;
        self.count += 1;
    }

    /// The TURN URL, login included, wiped once libdatachannel has copied it.
    pub fn zero(self: *Servers) void {
        std.crypto.secureZero(u8, &self.turn_z);
        self.list = .{ null, null };
        self.count = 0;
    }
};

fn copyZ(buf: anytype, s: []const u8) ![*:0]const u8 {
    if (s.len >= buf.len) return error.TooLong;
    @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return @ptrCast(buf);
}

/// `turn:` + user + `:` + password + `@` + the address's host and port, NUL-ended in `out`.
pub fn turnUrl(out: []u8, turn: []const u8, user: []const u8, password: []const u8) ![*:0]const u8 {
    if (!std.mem.startsWith(u8, turn, "turn:")) return error.NotTurn;
    if (user.len > max_login_bytes or password.len > max_login_bytes) return error.TooLong;
    var w: std.Io.Writer = .fixed(out[0 .. out.len - 1]);
    errdefer std.crypto.secureZero(u8, out);
    w.writeAll("turn:") catch return error.TooLong;
    encode(&w, user) catch return error.TooLong;
    w.writeByte(':') catch return error.TooLong;
    encode(&w, password) catch return error.TooLong;
    w.writeByte('@') catch return error.TooLong;
    w.writeAll(turn["turn:".len..]) catch return error.TooLong;
    out[w.end] = 0;
    return @ptrCast(out.ptr);
}

/// RFC 3986 unreserved bytes pass; every other byte is `%XX`, as libdatachannel's `url_decode` reads it.
fn encode(w: *std.Io.Writer, s: []const u8) !void {
    for (s) |c| {
        if (std.ascii.isAlphanumeric(c) or c == '-' or c == '.' or c == '_' or c == '~') {
            try w.writeByte(c);
        } else {
            try w.print("%{X:0>2}", .{c});
        }
    }
}

const testing = std.testing;

test "the TURN URL carries the login percent-encoded, and zero wipes it" {
    var s: Servers = .{};
    try s.build("stun:stun.example.org", "turn:relay.example.org:3478", "ann@home", "p:w@d/%");
    try testing.expectEqual(@as(usize, 2), s.count);
    try testing.expectEqualStrings("stun:stun.example.org", std.mem.span(s.list[0].?));
    try testing.expectEqualStrings("turn:ann%40home:p%3Aw%40d%2F%25@relay.example.org:3478", std.mem.span(s.list[1].?));
    s.zero();
    for (s.turn_z) |b| try testing.expectEqual(@as(u8, 0), b);
    try testing.expectEqual(@as(usize, 0), s.count);
}

test "no STUN and no TURN is no ICE server; an over-long login is refused" {
    var s: Servers = .{};
    try s.build("", "", "", "");
    try testing.expectEqual(@as(usize, 0), s.count);
    try s.build("", "turn:10.0.0.5", "u", "p");
    try testing.expectEqualStrings("turn:u:p@10.0.0.5", std.mem.span(s.list[0].?));
    const long: [max_login_bytes + 1]u8 = @splat('x');
    try testing.expectError(error.TooLong, s.build("", "turn:h", "u", &long));
    try testing.expectError(error.NotTurn, s.build("", "stun:h", "u", "p"));
}
