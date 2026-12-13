//! Taking the full screen and handing it back, read on the fake terminal and on a pipe: what
//! `Screen.deinit` writes, a terminal too small to take, the hold `enter` places with the
//! emergency restore a signal or a panic runs, and a terminating signal delivered for real.
const std = @import("std");
const screen = @import("../../src/console/screen.zig");
const terminal = @import("../../src/console/screen/terminal.zig");
const main = @import("../../src/main.zig");
const skin = @import("../../src/app/skin.zig");
const fx = @import("fx_harness.zig");
const testing = std.testing;

const leave = "\x1b[?7h\x1b[?1049l";

fn has(bytes: []const u8, seq: []const u8) bool {
    return std.mem.indexOf(u8, bytes, seq) != null;
}

/// The mode `on` switched on is off again by the end of `bytes`.
fn closed(bytes: []const u8, on: []const u8, off: []const u8) bool {
    const last_off = std.mem.lastIndexOf(u8, bytes, off) orelse return false;
    const last_on = std.mem.lastIndexOf(u8, bytes, on) orelse return true;
    return last_off > last_on;
}

/// Enter on the fake terminal, then leave: what each half wrote. The caller frees both.
fn enterAndLeave(rig: *fx.Rig, entered: *[]u8, left: *[]u8) !void {
    try rig.scr.enter();
    entered.* = try testing.allocator.dupe(u8, rig.frame.items);
    errdefer testing.allocator.free(entered.*);
    rig.reset();
    rig.scr.deinit();
    rig.left = true;
    left.* = try testing.allocator.dupe(u8, rig.frame.items);
}

test "screen teardown: leaving undoes each mode entering set, and the alternate screen goes last" {
    var rig: fx.Rig = undefined;
    try rig.init(testing.allocator, 30, 80);
    defer rig.deinit();
    const colour = "rgb:1111/2222/3333"; // what the terminal answered OSC 17;? with at the start
    @memcpy(rig.scr.saved_hl[0..colour.len], colour);
    rig.scr.saved_hl_len = colour.len;
    var entered: []u8 = undefined;
    var left: []u8 = undefined;
    try enterAndLeave(&rig, &entered, &left);
    defer testing.allocator.free(entered);
    defer testing.allocator.free(left);

    for ([_][]const u8{ "\x1b[?1049h\x1b[?7l", "\x1b[?1002h\x1b[?1006h" }) |seq| try testing.expect(has(entered, seq));
    try testing.expect(has(left, "\x1b[?1002l\x1b[?1006l")); // the mouse is the terminal's again
    try testing.expect(has(left, "\x1b]17;" ++ colour ++ "\x1b\\")); // its own highlight colour, as found
    try testing.expect(!has(left, "\x1b]117\x1b\\"));
    try testing.expect(std.mem.endsWith(u8, left, leave)); // autowrap back on, then the user's own screen
    // No frame is left open behind it: synchronized output is off and the cursor shows.
    try testing.expect(closed(left, "\x1b[?2026h", "\x1b[?2026l"));
    try testing.expect(closed(left, "\x1b[?25l", "\x1b[?25h"));
    try testing.expect(screen.current() == null);
}

test "screen teardown: a terminal that never told its highlight colour gets the reset, a cell-painting skin its colours back" {
    for (std.enums.values(skin.Skin)) |s| {
        const cells = skin.traitsOf(s).paints_cells;
        if (s != .none and !cells) continue;
        var rig: fx.Rig = undefined;
        try rig.init(testing.allocator, 30, 80);
        defer rig.deinit();
        try rig.scr.enter();
        skin.set(s);
        rig.reset();
        rig.scr.deinit();
        rig.left = true;
        const left = rig.frame.items;
        try testing.expect(has(left, "\x1b]117\x1b\\"));
        // OSC 110/111: the terminal's default foreground and background, before its screen returns.
        try testing.expectEqual(cells, has(left, "\x1b]110\x07\x1b]111\x07" ++ leave));
        try testing.expect(std.mem.endsWith(u8, left, leave));
    }
}

test "screen teardown: a terminal too small is refused with nothing taken; the smallest that fits is entered" {
    var probe: fx.Rig = undefined;
    try probe.init(testing.allocator, 60, 80);
    try probe.scr.enter();
    const header = probe.scr.headerRows();
    probe.deinit();
    try testing.expect(header > 0);

    const Case = struct { rows: u16, cols: u16, fits: bool };
    for ([_]Case{
        .{ .rows = header + 5, .cols = 80, .fits = true },
        .{ .rows = header + 4, .cols = 80, .fits = false },
        .{ .rows = 1, .cols = 80, .fits = false },
        .{ .rows = 60, .cols = 8, .fits = true },
        .{ .rows = 60, .cols = 7, .fits = false },
    }) |c| {
        var rig: fx.Rig = undefined;
        try rig.init(testing.allocator, c.rows, c.cols);
        defer rig.deinit();
        if (c.fits) {
            try rig.scr.enter();
            try testing.expect(screen.current() == &rig.scr);
            continue;
        }
        rig.left = true; // a refused `enter` has freed the screen itself
        try testing.expectError(screen.Screen.Error.TerminalTooSmall, rig.scr.enter());
        // The caller falls back to the plain editor on the user's own screen: no alternate
        // screen, no mouse tracking, no autowrap change, and no screen left current.
        for ([_][]const u8{ "\x1b[?1049h", "\x1b[?7l", "\x1b[?1002h", "\x1b[?1006h" }) |seq| try testing.expect(!has(rig.frame.items, seq));
        try testing.expect(screen.current() == null);
    }
}

fn drain(fd: std.posix.fd_t, out: *std.ArrayList(u8)) !void {
    var buf: [4096]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n <= 0) return;
        try out.appendSlice(testing.allocator, buf[0..@intCast(n)]);
    }
}

test "screen teardown: an entered screen is held for the emergency restore, and one that left is not" {
    const pipe = try std.Io.Threaded.pipe2(.{ .NONBLOCK = true });
    defer _ = std.c.close(pipe[0]);
    defer _ = std.c.close(pipe[1]);
    var got: std.ArrayList(u8) = .empty;
    defer got.deinit(testing.allocator);

    {
        // What a signal or a panic runs while the full screen is up hands the terminal back.
        var rig: fx.Rig = undefined;
        try rig.init(testing.allocator, 30, 80);
        defer rig.deinit();
        rig.scr.fd = pipe[1]; // a real descriptor: the restore writes with write(2), past the tap
        try rig.scr.enter();
        try drain(pipe[0], &got);
        try testing.expect(has(got.items, "\x1b[?1049h"));
        got.clearRetainingCapacity();
        terminal.restoreTerminal();
        try drain(pipe[0], &got);
        for ([_][]const u8{ "\x1b[?2026l", "\x1b[?1002l", "\x1b[?1006l", "\x1b[?7h", "\x1b[?1049l", "\x1b[?25h" }) |seq| try testing.expect(has(got.items, seq));
    }
    // Once the screen has left by itself there is nothing held: the restore is silent.
    var rig: fx.Rig = undefined;
    try rig.init(testing.allocator, 30, 80);
    defer rig.deinit();
    rig.scr.fd = pipe[1];
    try rig.scr.enter();
    rig.scr.deinit();
    rig.left = true;
    try drain(pipe[0], &got);
    try testing.expect(std.mem.endsWith(u8, got.items, leave));
    got.clearRetainingCapacity();
    terminal.restoreTerminal();
    try drain(pipe[0], &got);
    try testing.expectEqual(@as(usize, 0), got.items.len);
}

test "screen teardown: a terminating signal hands the terminal back, then ends the process as that signal meant" {
    const out = try std.Io.Threaded.pipe2(.{ .NONBLOCK = true });
    defer _ = std.c.close(out[0]);
    defer _ = std.c.close(out[1]);
    // Delivered in a forked copy of this process: the handler ends whoever it runs in.
    for ([_]std.posix.SIG{ .TERM, .HUP, .INT }) |sig| {
        terminal.holdScreen(out[1]);
        const pid = std.c.fork();
        if (pid == 0) {
            _ = std.c.raise(sig); // async-signal-safe, as is everything the handler runs
            std.c._exit(77); // the handler let the process live
        }
        terminal.releaseScreen();
        try testing.expect(pid > 0);
        var status: c_int = 0;
        while (std.c.waitpid(pid, &status, 0) != pid) {}
        try testing.expect(std.posix.W.IFSIGNALED(@bitCast(status)));
        try testing.expectEqual(sig, std.posix.W.TERMSIG(@bitCast(status)));
        var got: std.ArrayList(u8) = .empty;
        defer got.deinit(testing.allocator);
        try drain(out[0], &got);
        for ([_][]const u8{ "\x1b[?1002l", "\x1b[?7h", "\x1b[?1049l", "\x1b[?25h" }) |seq| try testing.expect(has(got.items, seq));
    }
    // QUIT's default action leaves a core file, so it is not raised: it is wired to what TERM is.
    var term: std.posix.Sigaction = undefined;
    var quit: std.posix.Sigaction = undefined;
    std.posix.sigaction(.TERM, null, &term);
    std.posix.sigaction(.QUIT, null, &quit);
    try testing.expect(term.handler.handler != null and term.handler.handler == quit.handler.handler);
}

/// The report a panic hands over to, in the forked copy: ends it with a status naming the message.
fn exitReport(msg: []const u8, _: ?usize) noreturn {
    std.c._exit(if (std.mem.eql(u8, msg, "boom")) 9 else 8);
}

test "screen teardown: a panic hands the terminal back before its report runs" {
    // The handler the shipped binary installs is this one, over the standard report.
    comptime std.debug.assert(main.panic == std.debug.FullPanic(terminal.restoringPanic(std.debug.defaultPanic)));
    const out = try std.Io.Threaded.pipe2(.{ .NONBLOCK = true });
    defer _ = std.c.close(out[0]);
    defer _ = std.c.close(out[1]);
    terminal.holdScreen(out[1]);
    const pid = std.c.fork();
    if (pid == 0) terminal.restoringPanic(exitReport)("boom", null);
    terminal.releaseScreen();
    try testing.expect(pid > 0);
    var status: c_int = 0;
    while (std.c.waitpid(pid, &status, 0) != pid) {}
    try testing.expect(std.posix.W.IFEXITED(@bitCast(status)));
    try testing.expectEqual(@as(u8, 9), std.posix.W.EXITSTATUS(@bitCast(status)));
    var got: std.ArrayList(u8) = .empty;
    defer got.deinit(testing.allocator);
    try drain(out[0], &got);
    for ([_][]const u8{ "\x1b[?1002l", "\x1b[?7h", "\x1b[?1049l", "\x1b[?25h" }) |seq| try testing.expect(has(got.items, seq));
}
