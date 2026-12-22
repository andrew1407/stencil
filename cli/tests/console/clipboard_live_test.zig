//! The system clipboard for real, both ways, as `/copy`, `/paste` and Ctrl-S use it (clipboard.zig).
//! Opt-in: `zig build test -Dclipboard-live` on a desktop session with the platform's tools (X11
//! xclip, Wayland wl-clipboard), since a run replaces what the clipboard holds. Each copy must return
//! inside the helper deadline: a tool forking a server that holds our pipes would fail it TimedOut.
const std = @import("std");
const clipboard = @import("../../src/clipboard.zig");
const testing = std.testing;
const sample = @embedFile("sample.png");

fn live() bool {
    return @import("test_options").clipboard_live;
}

test "live: an image goes onto the system clipboard and back, inside the deadline" {
    if (!live()) return error.SkipZigTest;
    const a = testing.allocator;
    const io = testing.io; // carries the runner's environment: DISPLAY / WAYLAND_DISPLAY reach the tools
    try clipboard.writeImage(a, io, sample);
    const back = try clipboard.readImage(a, io);
    defer a.free(back);
    try testing.expectEqualSlices(u8, sample, back);
}

test "live: a text goes onto the system clipboard and back, inside the deadline" {
    if (!live()) return error.SkipZigTest;
    const a = testing.allocator;
    const io = testing.io; // carries the runner's environment: DISPLAY / WAYLAND_DISPLAY reach the tools
    const text = "stencil — the selection, copied ✓";
    try clipboard.writeText(a, io, text);
    const back = try clipboard.readText(a, io);
    defer a.free(back);
    try testing.expectEqualStrings(text, std.mem.trimEnd(u8, back, "\n"));
}
