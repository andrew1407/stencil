//! `/pair` through console.handle (contracts/pair/pair-contract.md §6a, §7): the bare and the
//! wrong forms, a bad code's reason, and hosting the open picture — shared as a host project the
//! session syncs with, its pair address never remembered or connected to, a refused verb leaving
//! the pairing as it was, and plain local work once it leaves.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

test "console: /pair answers its bare, wrong and empty forms without starting anything" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&session, threaded.io(), "/pair");
    try testing.expectEqualStrings("not pairing\n", cap.text());
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, threaded.io(), "/pair leave");
    try testing.expect(std.mem.startsWith(u8, cap.text(), "error: not pairing"));
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, threaded.io(), "/pair join STENCIL-ANSWER-1:AAAA");
    try testing.expectEqualStrings("error: invalid pairing code (prefix) — paste the whole code\n", cap.text());
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, threaded.io(), "/pair frobnicate");
    try testing.expect(std.mem.startsWith(u8, cap.text(), "error: usage: /pair host"));
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, threaded.io(), "/pair status");
    try testing.expectEqualStrings("not pairing\n", cap.text());
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, threaded.io(), "/pair accept STENCIL-ANSWER-1:AAAA");
    try testing.expect(std.mem.startsWith(u8, cap.text(), "error: not pairing"));
    _ = try console.handle(&session, threaded.io(), "/pair invite sideways");
    try testing.expect(session.pair.pairing == null);
}

test "console: /pair host shares the open picture through its own responder, and leaving keeps it" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&session, io, "/blank 40 30 white");
    _ = try console.handle(&session, io, "/pair host");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "hosting as") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "sharing \"blank\"") != null);
    try testing.expect(session.hasRemote() and session.sync);
    try testing.expect(pair.isPairAddress(session.remote_url.?));
    try testing.expectEqual(@as(usize, 0), session.known_servers.items.len);
    const p = session.pair.pairing.?;
    p.lock();
    const shared = p.host.?.store.entries.count();
    p.unlock();
    try testing.expectEqual(@as(usize, 1), shared);

    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/pair status");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "0 guest(s)") != null);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/pair leave");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "pairing ended (you left)") != null);
    try testing.expect(!session.hasRemote());
    try testing.expectEqual(@as(usize, 0), session.servers.items.len);
    try testing.expect(session.hasImage());
}

/// An invite code that decodes: any `v=0` SDP behind a fresh secret.
fn offerCode(io: std.Io) ![]u8 {
    var sb: pair.codes.SecretBuf = undefined;
    return pair.codes.encode(testing.allocator, .offer, "v=0\r\ns=-\r\n", pair.codes.newSecret(io, &sb), "Elsewhere");
}

test "console: a /pair join or host that is refused leaves the pairing under way as it was" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&session, io, "/pair host");
    _ = try console.handle(&session, io, "/pair chat on");
    session.pair.peers_seen = 2;
    const code = try offerCode(io);
    defer a.free(code);
    var line: std.ArrayList(u8) = .empty;
    defer line.deinit(a);
    try line.print(a, "/pair join {s}", .{code});
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, line.items);
    _ = try console.handle(&session, io, "/pair join STENCIL-OFFER-1:AAAA");
    _ = try console.handle(&session, io, "/pair host");
    try testing.expect(std.mem.startsWith(u8, cap.text(), "error: pairing: AlreadyPairing\n"));
    try testing.expect(session.pair.chat_share);
    try testing.expectEqual(@as(usize, 2), session.pair.peers_seen);
    try testing.expectEqual(.hosting, session.pair.pairing.?.status().state);
}

test "console: /connect refuses a pair address, sending no token and remembering nothing" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var host = console.Session{ .gpa = a };
    defer host.deinit();
    var other = console.Session{ .gpa = a };
    defer other.deinit();
    other.server_tokens.single = "admin-secret";
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&host, io, "/pair host");
    var line: [128]u8 = undefined;
    const address = host.pair.address();
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&other, io, try std.fmt.bufPrint(&line, "/connect {s}", .{address}));
    _ = try console.handle(&other, io, try std.fmt.bufPrint(&line, "/connect {s}", .{address["https://".len..]}));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "reached only through '/pair'") != null);
    try testing.expectEqual(@as(usize, 0), other.servers.items.len);
    try testing.expectEqual(@as(usize, 0), other.known_servers.items.len);
}

test "console: a bare /disconnect or /reconnect leaves the pairing's connection, a named one is refused" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&session, io, "/blank 4 3 white");
    _ = try console.handle(&session, io, "/pair host");
    try testing.expectEqual(@as(usize, 1), session.servers.items.len);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/disconnect");
    _ = try console.handle(&session, io, "/reconnect");
    try testing.expectEqual(@as(usize, 2), std.mem.count(u8, cap.text(), "error: no server connections"));
    var line: [128]u8 = undefined;
    const address = session.pair.address();
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, try std.fmt.bufPrint(&line, "/disconnect {s}", .{address}));
    _ = try console.handle(&session, io, try std.fmt.bufPrint(&line, "/reconnect {s}", .{address}));
    try testing.expectEqual(@as(usize, 2), std.mem.count(u8, cap.text(), "reached only through '/pair'"));
    try testing.expectEqual(@as(usize, 1), session.servers.items.len);
    try testing.expect(session.hasRemote() and pair.isPairAddress(session.remote_url.?));
}
