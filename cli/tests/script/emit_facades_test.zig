//! `--script-emit` per facade: the python a label or a crop value is written into stays closed,
//! and a `@tilt` lands as each facade's tilt call with its pivot tokens literal.
const std = @import("std");
const scriptCore = @import("../../src/script/core.zig");
const emit = @import("../../src/script/emit.zig");
const common = @import("../../src/script/emit/common.zig");
const py = @import("../../src/script/emit/py.zig");
const renderAlloc = emit.renderAlloc;
const testing = std.testing;

test "a label or a crop value cannot break out of the python it is written into" {
    const gpa = testing.allocator;
    var s = try scriptCore.Script.parse("@source a.png:\n  @crop x1=10% aspect=3:2\n  @save\n");
    defer s.deinit();
    var out: std.Io.Writer.Allocating = .init(gpa);
    defer out.deinit();
    var bad: common.Refusal = .{};
    try py.write(&out.writer, s, "a.stc\nimport os\u{2028}", &bad);
    const text = out.written();
    try testing.expect(std.mem.indexOf(u8, text, "\nimport os") == null);
    try testing.expect(std.mem.indexOf(u8, text, "# Generated from a.stc?import os? by") != null);
    try testing.expect(std.mem.indexOf(u8, text, "editor.crop(\"x1=10% aspect=3:2\")") != null);

    // An aspect that would close the literal never lowers: the core refuses it first.
    var evil = try scriptCore.Script.parse("@source a.png:\n  @crop aspect=\"1:1\\\") ; import os ; (\\\"\"\n");
    defer evil.deinit();
    try testing.expect(evil.hasErrors());
}

test "a tilt emits as each facade takes it, its pivot tokens literal" {
    const gpa = testing.allocator;
    var s = try scriptCore.Script.parse("@source https://h/a.png:\n  @tilt 7.5\n  @tilt -30 at (10%, 2cm)\n  @line (1,1) (5,5)\n  @rotate-line 1 7.5\n  @rotate-line -1 -30 at (10%, 2cm)\n");
    defer s.deinit();
    var bad: common.Refusal = .{};
    const js = try renderAlloc(gpa, s, .js, "a.stc", &bad);
    defer gpa.free(js);
    try testing.expect(std.mem.indexOf(u8, js, "stencil.tilt(7.5);\n") != null);
    try testing.expect(std.mem.indexOf(u8, js, "stencil.rotateLine(1, 7.5);\n") != null);
    try testing.expect(std.mem.indexOf(u8, js, "stencil.rotateLine(-1, -30, _pt('10%', '2cm'));\n") != null);
    try testing.expect(std.mem.indexOf(u8, js, "stencil.tilt(-30, _pt('10%', '2cm'));\n") != null);
    const text = try renderAlloc(gpa, s, .py, "a.stc", &bad);
    defer gpa.free(text);
    try testing.expect(std.mem.indexOf(u8, text, "editor.tilt(7.5)\n") != null);
    try testing.expect(std.mem.indexOf(u8, text, "editor.rotate_line(1, 7.5)\n") != null);
    try testing.expect(std.mem.indexOf(u8, text, "editor.rotate_line(-1, -30, at=(_len(\"10%\", editor.image_size[0]), _len(\"2cm\", editor.image_size[1])))\n") != null);
    try testing.expect(std.mem.indexOf(u8, text, "editor.tilt(-30, at=(_len(\"10%\", editor.image_size[0]), _len(\"2cm\", editor.image_size[1])))\n") != null);
}
