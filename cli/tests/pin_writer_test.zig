//! The pin writers' CI gate (tests/pin_writer.zig): an update variable records off CI, and fails the
//! test under `CI`, so a CI run can never re-record the pins it is there to check.
const std = @import("std");
const pin_writer = @import("pin_writer.zig");
const testing = std.testing;

extern "c" fn setenv(name: [*:0]const u8, value: [*:0]const u8, overwrite: c_int) c_int;
extern "c" fn unsetenv(name: [*:0]const u8) c_int;

test "pin writer: an update variable records off CI and is refused under CI" {
    const probe = "STENCIL_PIN_WRITER_PROBE";
    const had_ci = std.c.getenv("CI");
    var saved: [256]u8 = undefined;
    const ci_value: ?[:0]const u8 = if (had_ci) |v| try std.fmt.bufPrintSentinel(&saved, "{s}", .{std.mem.span(v)}, 0) else null;
    defer {
        _ = unsetenv(probe);
        if (ci_value) |v| _ = setenv("CI", v, 1) else _ = unsetenv("CI");
    }
    _ = unsetenv("CI");
    try testing.expect(!try pin_writer.recording(probe));
    _ = setenv(probe, "0", 1);
    try testing.expect(!try pin_writer.recording(probe));
    _ = setenv(probe, "1", 1);
    try testing.expect(try pin_writer.recording(probe));
    _ = setenv("CI", "true", 1);
    try testing.expectError(error.PinWriterUnderCi, pin_writer.recording(probe));
}
