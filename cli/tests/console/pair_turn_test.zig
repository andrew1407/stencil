//! `/pair turn` (contracts/pair/pair-contract.md §8): the login's address and username on the line,
//! the password asked for hidden and held only by the session, never printed, echoed or remembered;
//! the pairing gathers with it, and it goes on `/pair turn off`, after its TTL (a fake clock) and at exit.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const line_edit = @import("../../src/console/line_edit/line_edit.zig");
const loop = @import("../../src/console/loop.zig");
const turn = @import("../../src/console/handlers/pair/turn.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

const password = "hunter2-turn-secret";

var clock_vt: std.Io.VTable = undefined;
var clock_ms: i64 = 1_700_000_000_000;
fn clockNow(_: ?*anyopaque, _: std.Io.Clock) std.Io.Timestamp {
    return .{ .nanoseconds = @as(i96, clock_ms) * std.time.ns_per_ms };
}
fn fakeClock(base: std.Io) std.Io {
    clock_vt = base.vtable.*;
    clock_vt.now = clockNow;
    return .{ .userdata = base.userdata, .vtable = &clock_vt };
}

const Reader = struct {
    answer: []const u8,
    asked: usize = 0,
    fn read(ctx: ?*anyopaque, question: []const u8, out: []u8) ?usize {
        const self: *Reader = @ptrCast(@alignCast(ctx.?));
        self.asked += 1;
        std.testing.expectEqualStrings("TURN password (input hidden): ", question) catch unreachable;
        @memcpy(out[0..self.answer.len], self.answer);
        return self.answer.len;
    }
};

test "/pair turn holds the login, shows it without the password, and the pairing gathers with it" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = fakeClock(threaded.io());
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var reader = Reader{ .answer = password };
    var session = console.Session{ .gpa = a, .secret_fn = Reader.read, .secret_ctx = &reader, .secret_tty = true };
    defer session.deinit();

    _ = try console.handle(&session, io, "/pair turn");
    try testing.expectEqualStrings("TURN relay: none\n", cap.text());
    _ = try console.handle(&session, io, "/pair turn turn:relay.example.org:3478 ann");
    try testing.expectEqual(@as(usize, 1), reader.asked);
    try testing.expectEqualStrings(password, session.pair.turn.password);
    try testing.expectEqual(clock_ms + turn.ttl_ms, session.pair.turn.expires_ms);
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/pair turn");
    try testing.expect(std.mem.startsWith(u8, cap.text(), "TURN relay turn:relay.example.org:3478 as \"ann\" — held until "));

    _ = try console.handle(&session, io, "/blank 40 30 white");
    _ = try console.handle(&session, io, "/pair host");
    const p = session.pair.pairing.?;
    try testing.expectEqualStrings("turn:relay.example.org:3478", p.opts.turn);
    try testing.expectEqualStrings(password, p.opts.turn_password);
    _ = try console.handle(&session, io, "/pair turn off");
    try testing.expect(std.mem.endsWith(u8, cap.text(), "TURN login forgotten\n"));
    try testing.expectEqual(@as(usize, 0), p.opts.turn.len + p.opts.turn_username.len + p.opts.turn_password.len);
    try testing.expect(!session.pair.turn.held());
    _ = try console.handle(&session, io, "/pair turn off");
    try testing.expect(std.mem.endsWith(u8, cap.text(), "TURN relay: none\n"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), password) == null);
}

test "/pair turn refuses a bad address, a typed password and an empty one, holding nothing" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = fakeClock(threaded.io());
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var reader = Reader{ .answer = "  " };
    var session = console.Session{ .gpa = a, .secret_fn = Reader.read, .secret_ctx = &reader, .secret_tty = true };
    defer session.deinit();

    for ([_][]const u8{ "turns:relay.example.org:5349", "turn:ann:pw@relay.example.org", "turn:h:3478?transport=tcp" }) |bad| {
        cap.buf.clearRetainingCapacity();
        var lb: [96]u8 = undefined;
        _ = try console.handle(&session, io, try std.fmt.bufPrint(&lb, "/pair turn {s} ann", .{bad}));
        try testing.expect(std.mem.startsWith(u8, cap.text(), "error: a TURN address is turn:<host>[:<port>]"));
    }
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/pair turn turn:h ann " ++ password);
    try testing.expect(std.mem.startsWith(u8, cap.text(), "error: the TURN password is never typed on the line"));
    _ = try console.handle(&session, io, "/pair turn turn:h ann");
    try testing.expect(std.mem.endsWith(u8, cap.text(), "no password entered — the TURN login is unchanged\n"));
    try testing.expectEqual(@as(usize, 1), reader.asked);
    try testing.expect(!session.pair.turn.held());
    session.secret_fn = null;
    _ = try console.handle(&session, io, "/pair turn turn:h ann");
    try testing.expect(std.mem.endsWith(u8, cap.text(), "error: nothing to read a TURN password from here\n"));
}

test "a TURN login is dropped once its session time is up, said so at the next /pair" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = fakeClock(threaded.io());
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var reader = Reader{ .answer = password };
    var session = console.Session{ .gpa = a, .secret_fn = Reader.read, .secret_ctx = &reader, .secret_tty = true };
    defer session.deinit();

    _ = try console.handle(&session, io, "/pair turn turn:10.0.0.5 ann");
    clock_ms += turn.ttl_ms - 1;
    _ = try console.handle(&session, io, "/pair turn");
    try testing.expect(session.pair.turn.held());
    clock_ms += 1;
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/pair turn");
    try testing.expectEqualStrings("note: the TURN login's session time is up — it was dropped\nTURN relay: none\n", cap.text());
    try testing.expect(!session.pair.turn.held());
}

test "a password typed after /pair turn's username is masked in the history and on the plain terminal" {
    const a = testing.allocator;
    const in = try std.Io.Threaded.pipe2(.{});
    defer _ = std.c.close(in[0]);
    defer _ = std.c.close(in[1]);
    const out = try std.Io.Threaded.pipe2(.{});
    defer _ = std.c.close(out[0]);
    var ed = line_edit.Editor{ .fd_in = in[0], .fd_out = out[1], .orig = std.mem.zeroes(std.posix.termios) };
    var hist = line_edit.History{ .gpa = a };
    defer hist.deinit();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var sbuf: [line_edit.max_line]u8 = undefined;

    _ = loop.recordLine(&session, &ed, null, &hist, "/pair turn turn:h ann " ++ password, &sbuf);
    _ = std.c.close(out[1]);
    var got: [4096]u8 = undefined;
    const n: usize = @intCast(std.c.read(out[0], &got, got.len));
    try testing.expect(std.mem.indexOf(u8, got[0..n], turn.masked_echo["/pair".len..]) != null);
    try testing.expect(std.mem.indexOf(u8, got[0..n], password) == null);
    try testing.expectEqualStrings("/pair turn", hist.items.items[0]);
}

test "a re-shared chat names each guest's turn by its sender, never the host" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    _ = try console.handle(&session, io, "/pair host");
    try session.appendChatTurn(.user, "mine");
    try session.appendGuestTurn("theirs", "Ann");
    try session.appendGuestTurn("anon", "");
    _ = try console.handle(&session, io, "/pair chat on");
    const p = session.pair.pairing.?;
    p.lock();
    defer p.unlock();
    const kept = p.host.?.chat.entries.items;
    try testing.expectEqual(@as(usize, 3), kept.len);
    try testing.expectEqualStrings(p.name(), kept[0].by);
    try testing.expectEqualStrings("Ann", kept[1].by);
    try testing.expectEqualStrings("Guest", kept[2].by);
}
