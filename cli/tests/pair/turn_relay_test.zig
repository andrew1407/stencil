// A TURN relay in the pairing (contracts/pair/pair-contract.md §8): libjuice's own TURN server on
// 127.0.0.1 with one login; an invite made with it carries a `typ relay` candidate and never the
// login, a relay-only link opens through it, and a wrong password still pairs directly. Needs -Dpair.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const testing = std.testing;

const user = "relay-user";
const password = "relay-pass:@/%";

const Credentials = extern struct { username: [*:0]const u8, password: [*:0]const u8, allocations_quota: c_int };
const ServerConfig = extern struct {
    credentials: ?[*]Credentials = null,
    credentials_count: c_int = 0,
    max_allocations: c_int = 0,
    max_peers: c_int = 0,
    bind_address: ?[*:0]const u8 = null,
    external_address: ?[*:0]const u8 = null,
    port: u16 = 0,
    relay_port_range_begin: u16 = 0,
    relay_port_range_end: u16 = 0,
    realm: ?[*:0]const u8 = null,
};
const JuiceServer = opaque {};
extern fn juice_server_create(config: *const ServerConfig) ?*JuiceServer;
extern fn juice_server_destroy(server: *JuiceServer) void;
extern fn juice_server_get_port(server: *JuiceServer) u16;

/// A TURN server on 127.0.0.1 that advertises its relays there too; `url` is `turn:127.0.0.1:<port>`.
fn startServer(url: *[32]u8) !struct { *JuiceServer, []const u8 } {
    var creds = [_]Credentials{.{ .username = user, .password = password, .allocations_quota = 0 }};
    const s = juice_server_create(&.{ .credentials = &creds, .credentials_count = 1, .bind_address = "127.0.0.1", .external_address = "127.0.0.1" }) orelse return error.NoServer;
    return .{ s, try std.fmt.bufPrint(url, "turn:127.0.0.1:{d}", .{juice_server_get_port(s)}) };
}

fn waitJoined(io: std.Io, p: *pair.Pairing) !void {
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (p.status().state != .joined) {
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 20_000) return error.Timeout;
        try io.sleep(.fromMilliseconds(20), .awake);
    }
}

fn expectNoLogin(text: []const u8) !void {
    try testing.expect(std.mem.indexOf(u8, text, user) == null);
    try testing.expect(std.mem.indexOf(u8, text, password) == null);
}

/// Pairs a host and a guest gathering with `opts`; true when the offer carried a relay candidate.
fn pairWith(io: std.Io, opts: pair.Options) !bool {
    const a = testing.allocator;
    const host = try pair.Pairing.create(a, io, "Host", opts);
    defer host.destroy();
    const guest = try pair.Pairing.create(a, io, "Guest", opts);
    defer guest.destroy();
    try host.startHosting();
    const offer = try host.invite();
    defer a.free(offer);
    try expectNoLogin(offer);
    var decoded = try pair.codes.decode(a, .offer, offer);
    defer decoded.deinit(a);
    try expectNoLogin(decoded.sdp);
    var joined: pair.Joined = .{};
    try guest.join(offer, &joined);
    defer a.free(joined.code);
    try expectNoLogin(joined.code);
    var accepted: pair.Accepted = .{};
    try host.accept(joined.code, &accepted);
    try waitJoined(io, guest);
    return std.mem.indexOf(u8, decoded.sdp, "typ relay") != null;
}

test "pair turn: an invite gathers a relay candidate, carries no login, and the relay carries the link" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var ub: [32]u8 = undefined;
    const server, const url = try startServer(&ub);
    defer juice_server_destroy(server);
    const opts: pair.Options = .{ .bind = "127.0.0.1", .turn = url, .turn_username = user, .turn_password = password };
    try testing.expect(try pairWith(threaded.io(), opts));
    var relayed = opts;
    relayed.relay_only = true;
    try testing.expect(try pairWith(threaded.io(), relayed));
}

test "pair turn: a wrong password gathers no relay candidate, and the pair still links directly" {
    if (!pair.rtc.enabled) return error.SkipZigTest;
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var ub: [32]u8 = undefined;
    const server, const url = try startServer(&ub);
    defer juice_server_destroy(server);
    try testing.expect(!try pairWith(threaded.io(), .{ .bind = "127.0.0.1", .turn = url, .turn_username = user, .turn_password = "wrong" }));
}
