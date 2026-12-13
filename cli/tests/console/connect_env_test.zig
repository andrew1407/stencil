//! `/connect` against a gated server on loopback: with no token typed, the URL's
//! `STENCIL_SERVER_TOKENS` entry (else `STENCIL_SERVER_TOKEN`) is what it dials with, a typed
//! token still wins, and the token itself never reaches the console's output — nor its echo or
//! history; a launch link's token unlike the saved one is asked about first.
const std = @import("std");
const console = @import("../../src/console.zig");
const args = @import("../../src/args.zig");
const logo = @import("../../src/app/logo.zig");
const Capture = @import("console_harness.zig").Capture;
const connections = @import("../../src/console/handlers/connections.zig");
const hooks = @import("../../src/console/hooks.zig");
const loopback = @import("../net/loopback.zig");
const testing = std.testing;

/// A server that knows one session token, `good`, and mints for nobody: a connection
/// stands only if the handshake carried that token.
const Gate = struct {
    const good = "env-secret-tok";

    srv: loopback.Serving(Gate),
    port: u16,

    /// `start` sets every field the serve loop reads (`stopping` included), so a rig declared
    /// `undefined` on a stack an earlier test's gate used starts clean.
    fn start(self: *Gate) !void {
        try self.srv.start(self, answer, 40121, 40200, false);
        self.port = self.srv.port;
    }

    fn stop(self: *Gate) void {
        self.srv.stop();
    }

    fn answer(_: *Gate, io: std.Io, stream: std.Io.net.Stream, _: *const std.atomic.Value(bool)) void {
        var rbuf: [4096]u8 = undefined;
        var reader = stream.reader(io, &rbuf);
        var probe = false;
        var authorized = false;
        while (reader.interface.takeDelimiterInclusive('\n')) |line| {
            if (line.len <= 2) break; // the blank line ending the request head
            if (std.mem.startsWith(u8, line, "GET /auth/session ")) probe = true;
            if (std.ascii.startsWithIgnoreCase(line, "authorization: Bearer " ++ good ++ "\r")) authorized = true;
        } else |_| {}
        const ok = probe and authorized;
        const body = if (ok) "{\"sessionId\":\"s1\",\"expiresAt\":1}" else "{\"code\":\"unauthorized\",\"message\":\"no\"}";
        var wbuf: [512]u8 = undefined;
        var writer = stream.writer(io, &wbuf);
        writer.interface.print("HTTP/1.1 {s}\r\nContent-Type: application/json\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n{s}", .{
            if (ok) "200 OK" else "401 Unauthorized", body.len, body,
        }) catch return;
        writer.interface.flush() catch {};
    }
};

/// Whether `/connect <url><typed>` stands with the environment's `tokens`.
fn connects(io: std.Io, url: []const u8, tokens: args.EnvTokens, typed: []const u8) !bool {
    var session = console.Session{ .gpa = testing.allocator, .server_tokens = tokens };
    defer session.deinit();
    var line_buf: [128]u8 = undefined;
    _ = try console.handle(&session, io, try std.fmt.bufPrint(&line_buf, "/connect {s}{s}", .{ url, typed }));
    return session.servers.items.len == 1;
}

test "/connect with no token dials with the URL's STENCIL_SERVER_TOKENS entry, else STENCIL_SERVER_TOKEN" {
    var gate: Gate = undefined;
    try gate.start();
    defer gate.stop();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var out = Capture.init(testing.allocator);
    defer out.deinit();
    out.install();
    defer logo.clearSink();

    var url_buf: [64]u8 = undefined;
    const url = try std.fmt.bufPrint(&url_buf, "http://127.0.0.1:{d}", .{gate.port});
    var map_buf: [160]u8 = undefined;
    const map = try std.fmt.bufPrint(&map_buf, "http://127.0.0.1:1=wrong-tok, {s}={s}", .{ url, Gate.good });

    try testing.expect(!try connects(io, url, .{}, "")); // nothing to dial with: an anonymous mint, refused
    try testing.expect(try connects(io, url, .{ .single = Gate.good }, ""));
    try testing.expect(try connects(io, url, .{ .per_origin = map, .single = "wrong-tok" }, "")); // its origin's entry
    try testing.expect(!try connects(io, url, .{ .per_origin = map, .single = Gate.good }, " typed-wrong-tok")); // typed wins
    try testing.expect(std.mem.indexOf(u8, out.text(), "connected to") != null);
    try testing.expect(std.mem.indexOf(u8, out.text(), Gate.good) == null); // never printed
}

/// Whether `/open <app>#connect=<url>` stands with the environment's `tokens`.
fn linkConnects(io: std.Io, url: []const u8, tokens: args.EnvTokens) !bool {
    var session = console.Session{ .gpa = testing.allocator, .server_tokens = tokens };
    defer session.deinit();
    var line_buf: [160]u8 = undefined;
    _ = try console.handle(&session, io, try std.fmt.bufPrint(&line_buf, "/open https://app.example/#connect={s}", .{url}));
    return session.servers.items.len == 1;
}

test "a launch link's server never gets STENCIL_SERVER_TOKEN; its own STENCIL_SERVER_TOKENS entry still applies" {
    var gate: Gate = undefined;
    try gate.start();
    defer gate.stop();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var out = Capture.init(testing.allocator);
    defer out.deinit();
    out.install();
    defer logo.clearSink();

    var url_buf: [64]u8 = undefined;
    const url = try std.fmt.bufPrint(&url_buf, "http://127.0.0.1:{d}", .{gate.port});
    var map_buf: [160]u8 = undefined;
    const map = try std.fmt.bufPrint(&map_buf, "{s}={s}", .{ url, Gate.good });

    try testing.expect(!try linkConnects(io, url, .{ .single = Gate.good })); // the unscoped token stays home
    try testing.expect(try linkConnects(io, url, .{ .per_origin = map }));
    try testing.expect(std.mem.indexOf(u8, out.text(), Gate.good) == null);
}

/// A confirm that answers `yes` and counts the questions.
const Answer = struct {
    yes: bool,
    asked: usize = 0,
    fn ask(ctx: ?*anyopaque, _: []const u8) bool {
        const self: *Answer = @ptrCast(@alignCast(ctx.?));
        self.asked += 1;
        return self.yes;
    }
};

/// Whether `/open <app>#connect=<url>&token=<token>` stands, saved `per_origin`, answered by `answer` (null: nobody to ask).
fn linkWithToken(io: std.Io, url: []const u8, per_origin: []const u8, token: []const u8, answer: ?*Answer) !bool {
    var session = console.Session{ .gpa = testing.allocator, .server_tokens = .{ .per_origin = per_origin } };
    defer session.deinit();
    if (answer) |ans| {
        session.confirm_fn = Answer.ask;
        session.confirm_ctx = ans;
    }
    var line_buf: [200]u8 = undefined;
    _ = try console.handle(&session, io, try std.fmt.bufPrint(&line_buf, "/open https://app.example/#connect={s}&token={s}", .{ url, token }));
    return session.servers.items.len == 1;
}

test "a launch link's token unlike the saved one is asked about first; declined or unasked, nothing connects" {
    var gate: Gate = undefined;
    try gate.start();
    defer gate.stop();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var out = Capture.init(testing.allocator);
    defer out.deinit();
    out.install();
    defer logo.clearSink();

    var url_buf: [64]u8 = undefined;
    const url = try std.fmt.bufPrint(&url_buf, "http://127.0.0.1:{d}", .{gate.port});
    var map_buf: [160]u8 = undefined;
    const stale = try std.fmt.bufPrint(&map_buf, "{s}=stale-saved-tok", .{url});
    var same_buf: [160]u8 = undefined;
    const same = try std.fmt.bufPrint(&same_buf, "{s}={s}", .{ url, Gate.good });

    try testing.expect(!try linkWithToken(io, url, stale, Gate.good, null)); // non-interactive: refused
    var no = Answer{ .yes = false };
    try testing.expect(!try linkWithToken(io, url, stale, Gate.good, &no));
    try testing.expectEqual(@as(usize, 1), no.asked);
    var yes = Answer{ .yes = true };
    try testing.expect(try linkWithToken(io, url, stale, Gate.good, &yes)); // agreed: the link's token, this session
    try testing.expectEqual(@as(usize, 1), yes.asked);
    var unasked = Answer{ .yes = false };
    try testing.expect(try linkWithToken(io, url, same, Gate.good, &unasked)); // the saved token itself: no question
    try testing.expect(try linkWithToken(io, url, "", Gate.good, &unasked)); // nothing saved: no question
    try testing.expectEqual(@as(usize, 0), unasked.asked);
    try testing.expect(std.mem.indexOf(u8, out.text(), "left unconnected") != null);
    try testing.expect(std.mem.indexOf(u8, out.text(), Gate.good) == null);
}

test "a token typed after a /connect URL is echoed as the mask and left out of the history" {
    var mb: hooks.MaskBuf = undefined;
    const m = hooks.maskOf("/connect https://a.example tok-1, b.example:8080 https://c.example tok-3", &mb).?;
    try testing.expectEqualStrings("/connect https://a.example •••••••• b.example:8080 https://c.example ••••••••", m.echo);
    try testing.expectEqualStrings("/connect https://a.example b.example:8080 https://c.example", m.history);
    try testing.expect(hooks.maskOf("/connect https://a.example b.example", &mb) == null); // no token typed
    try testing.expect(hooks.maskOf("/connections admin", &mb) == null);
    var long_buf: [3100]u8 = undefined; // every other word a token: past the echo's room
    @memcpy(long_buf[0..19], "/connect a.example ");
    for (0..1500) |i| @memcpy(long_buf[19 + 2 * i ..][0..2], "x ");
    const lm = hooks.maskOf(long_buf[0 .. 19 + 3000], &mb).?;
    try testing.expectEqualStrings("/connect ••••••••", lm.echo);
    try testing.expect(std.mem.indexOf(u8, lm.history, "x") != null); // a lone word after a token is a URL entry
}

test "parseConnFilter: blank/all lists everything, admin+session filter, junk = usage" {
    try testing.expectEqual(connections.ConnFilter.all, connections.parseConnFilter("").?);
    try testing.expectEqual(connections.ConnFilter.all, connections.parseConnFilter("  ").?);
    try testing.expectEqual(connections.ConnFilter.all, connections.parseConnFilter("ALL").?);
    try testing.expectEqual(connections.ConnFilter.admin, connections.parseConnFilter("admin").?);
    try testing.expectEqual(connections.ConnFilter.session, connections.parseConnFilter(" Session ").?);
    try testing.expect(connections.parseConnFilter("bogus") == null);
    try testing.expect(connections.parseConnFilter("adminx") == null);

    // "session" means non-admin, which includes an anonymously-minted connection.
    try testing.expect(connections.connFilterMatches(.all, .none) and connections.connFilterMatches(.all, .admin));
    try testing.expect(connections.connFilterMatches(.admin, .admin));
    try testing.expect(!connections.connFilterMatches(.admin, .session) and !connections.connFilterMatches(.admin, .none));
    try testing.expect(connections.connFilterMatches(.session, .session) and connections.connFilterMatches(.session, .none));
    try testing.expect(!connections.connFilterMatches(.session, .admin));
}
