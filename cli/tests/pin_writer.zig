//! The one gate every pin writer passes: an update variable (STENCIL_UPDATE_PINS, _FX_PINS, _ORACLE)
//! records only off CI. With `CI` set — every CI runner sets it — asking to record fails the test, so a
//! pin can only be re-recorded on purpose on a workstation, never quietly by a run that should check it.
const std = @import("std");

/// Whether the variable `name` asks to record ("" and "0" do not); under `CI` a request is an error.
pub fn recording(name: [*:0]const u8) error{PinWriterUnderCi}!bool {
    const v = std.c.getenv(name) orelse return false;
    const s = std.mem.span(v);
    if (s.len == 0 or std.mem.eql(u8, s, "0")) return false;
    const ci = std.c.getenv("CI") orelse return true;
    if (std.mem.span(ci).len == 0) return true;
    std.debug.print("{s} is set under CI: pins are recorded off CI only\n", .{name});
    return error.PinWriterUnderCi;
}
