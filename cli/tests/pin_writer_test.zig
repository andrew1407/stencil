//! The pin writers' CI gate (tests/pin_writer.zig): an update variable records off CI, and fails the
//! test under `CI`, so a CI run can never re-record the pins it is there to check.
const std = @import("std");
const pin_writer = @import("pin_writer.zig");
const testing = std.testing;

test "pin writer: an update variable records off CI and is refused under CI" {
    const probe = "STENCIL_PIN_WRITER_PROBE";
    try testing.expect(!try pin_writer.decide(probe, null, null));
    try testing.expect(!try pin_writer.decide(probe, "", null));
    try testing.expect(!try pin_writer.decide(probe, "0", null));
    try testing.expect(try pin_writer.decide(probe, "1", null));
    try testing.expect(try pin_writer.decide(probe, "1", ""));
    try testing.expect(!try pin_writer.decide(probe, "0", "true"));
    try testing.expectError(error.PinWriterUnderCi, pin_writer.decide(probe, "1", "true"));
}

test "pin writer: an unset update variable never records, whatever CI says" {
    try testing.expect(!try pin_writer.recording("STENCIL_PIN_WRITER_PROBE_UNSET"));
}
