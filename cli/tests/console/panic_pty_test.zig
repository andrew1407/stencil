// The panic hook end to end: the probe (probe_root.zig, main.zig's own `panic`) holds a real pty in
// raw mode on the alternate screen and panics; the screen is handed back before the report, and the
// pty is left in canonical, echoing mode.
const std = @import("std");
const builtin = @import("builtin");
const test_options = @import("test_options");
const testing = std.testing;

extern "c" fn posix_openpt(flags: c_int) c_int;
extern "c" fn grantpt(fd: c_int) c_int;
extern "c" fn unlockpt(fd: c_int) c_int;
extern "c" fn ptsname(fd: c_int) ?[*:0]const u8;

/// The modes as the console's `terminal.getAttr` reads them: on Linux the kernel's ioctl, which fills Zig's termios
/// exactly, where glibc's tcgetattr writes its larger struct past it.
fn modesOf(fd: std.posix.fd_t) !std.posix.termios {
    if (builtin.os.tag != .linux) return std.posix.tcgetattr(fd);
    var t: std.posix.termios = undefined;
    if (std.os.linux.errno(std.os.linux.tcgetattr(fd, &t)) != .SUCCESS) return error.NotATerminal;
    return t;
}

const Waiter = struct {
    child: *std.process.Child,
    io: std.Io,
    term: ?std.process.Child.Term = null,
    done: std.atomic.Value(bool) = .init(false),

    fn run(self: *Waiter) void {
        self.term = self.child.wait(self.io) catch null;
        self.done.store(true, .release);
    }
};

test "a panic gives the pty back: the screen restored before the report, raw mode undone" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();

    const flags: std.posix.O = .{ .ACCMODE = .RDWR, .NOCTTY = true };
    const master = posix_openpt(@bitCast(flags));
    if (master < 0) return error.NoPty;
    defer _ = std.c.close(master);
    if (grantpt(master) != 0 or unlockpt(master) != 0) return error.NoPty;
    const name = ptsname(master) orelse return error.NoPty;
    const slave = std.c.open(name, flags);
    if (slave < 0) return error.NoPty;
    defer _ = std.c.close(slave);
    const tty: std.Io.File = .{ .handle = slave, .flags = .{ .nonblocking = false } };

    var child = try std.process.spawn(io, .{ .argv = &.{test_options.panic_probe}, .stdin = .{ .file = tty }, .stdout = .{ .file = tty }, .stderr = .{ .file = tty } });
    var waiter = Waiter{ .child = &child, .io = io };
    const t = try std.Thread.spawn(.{}, Waiter.run, .{&waiter});
    defer t.join();

    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(a);
    var buf: [4096]u8 = undefined;
    var fds = [_]std.posix.pollfd{.{ .fd = master, .events = std.posix.POLL.IN, .revents = 0 }};
    var quiet_after_exit: u8 = 0;
    var beats: u32 = 0;
    while (quiet_after_exit < 2 and beats < 200) : (beats += 1) {
        const ready = std.posix.poll(&fds, 50) catch 0;
        if (ready > 0 and fds[0].revents & std.posix.POLL.IN != 0) {
            const n = std.c.read(master, &buf, buf.len);
            if (n > 0) try out.appendSlice(a, buf[0..@intCast(n)]);
            continue;
        }
        if (waiter.done.load(.acquire)) quiet_after_exit += 1;
    }
    if (!waiter.done.load(.acquire)) child.kill(io);

    const text = out.items;
    const restored = std.mem.indexOf(u8, text, "\x1b[?1049l\x1b[?25h") orelse return error.ScreenNotRestored;
    const reported = std.mem.indexOf(u8, text, "panic: probe") orelse return error.NoPanicReport;
    try testing.expect(restored < reported);
    try testing.expect(std.mem.indexOf(u8, text, "\x1b[?1049h").? < restored);
    const after = try modesOf(slave);
    try testing.expect(after.lflag.ICANON and after.lflag.ECHO);
    try testing.expect(waiter.term != null and waiter.term.? == .signal);
}
