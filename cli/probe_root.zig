// The panic probe for tests/console/panic_pty_test.zig: holds its terminal the way the console does
// (raw mode, the alternate screen, the cursor hidden), then panics under main.zig's own handler.
// Rooted at cli/, as test_root.zig is; built for the tests, never installed.
const std = @import("std");
const terminal = @import("src/console/screen/terminal.zig");

pub const panic = @import("src/main.zig").panic;

comptime {
    _ = @import("src/media/imageAlloc.zig"); // the allocator the linked stb decoder calls
}

pub fn main() void {
    const orig = std.posix.tcgetattr(std.posix.STDIN_FILENO) catch @panic("stdin is not a terminal");
    var raw = orig;
    raw.lflag.ICANON = false;
    raw.lflag.ECHO = false;
    std.posix.tcsetattr(std.posix.STDIN_FILENO, .FLUSH, raw) catch @panic("raw mode refused");
    terminal.holdRaw(std.posix.STDIN_FILENO, orig);
    const enter = "\x1b[?1049h\x1b[?25l";
    _ = std.c.write(std.posix.STDOUT_FILENO, enter, enter.len);
    terminal.holdScreen(std.posix.STDOUT_FILENO);
    @panic("probe");
}
