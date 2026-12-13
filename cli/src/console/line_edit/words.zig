//! Word boundaries for the word-wise moves and deletes, and the common prefix tab completion
//! fills in.
const setCommand = @import("line_edit.zig").setCommand;
const std = @import("std");
const testing = std.testing;

// A word character for cursor motion: anything non-whitespace. Word jumps skip a run of
// separators, then the run of word characters (bash/emacs-style).
fn isWordChar(c: u8) bool {
    return c > ' ' and c != 0x7f;
}

/// One word to the LEFT of `pos`: back over separators, then over the word. 0 at line start.
pub fn wordLeft(line: []const u8, pos: usize) usize {
    var p = @min(pos, line.len);
    while (p > 0 and !isWordChar(line[p - 1])) p -= 1;
    while (p > 0 and isWordChar(line[p - 1])) p -= 1;
    return p;
}

/// One word to the RIGHT of `pos`: forward over separators, then over the word. `line.len` at end.
pub fn wordRight(line: []const u8, pos: usize) usize {
    var p = @min(pos, line.len);
    while (p < line.len and !isWordChar(line[p])) p += 1;
    while (p < line.len and isWordChar(line[p])) p += 1;
    return p;
}

/// Where the character before `pos` starts: back over UTF-8 continuation bytes, so a step or a
/// Backspace never leaves half a character in the line.
pub fn charLeft(line: []const u8, pos: usize) usize {
    var p = @min(pos, line.len) -| 1;
    while (p > 0 and line[p] & 0xC0 == 0x80) p -= 1;
    return p;
}

/// Where the character after the one at `pos` starts; `line.len` at the end.
pub fn charRight(line: []const u8, pos: usize) usize {
    var p = @min(pos + 1, line.len);
    while (p < line.len and line[p] & 0xC0 == 0x80) p += 1;
    return p;
}

// Length of the common case-insensitive prefix of `a` and `b`.
pub fn commonLen(a: []const u8, b: []const u8) usize {
    const n = @min(a.len, b.len);
    var i: usize = 0;
    while (i < n and std.ascii.toLower(a[i]) == std.ascii.toLower(b[i])) : (i += 1) {}
    return i;
}

pub fn copyInto(buf: []u8, src: []const u8) usize {
    const n = @min(buf.len, src.len);
    @memcpy(buf[0..n], src[0..n]);
    return n;
}

test "completion helpers: common prefix and command fill-in" {
    try testing.expectEqual(@as(usize, 2), commonLen("reset", "redo")); // "re"
    try testing.expectEqual(@as(usize, 0), commonLen("crop", "save"));
    try testing.expectEqual(@as(usize, 6), commonLen("ROTATE", "rotate")); // case-insensitive

    var buf: [32]u8 = undefined;
    try testing.expectEqualStrings("/upload ", buf[0..setCommand(&buf, true, "upload", true)]);
    try testing.expectEqualStrings("rotate", buf[0..setCommand(&buf, false, "rotate", false)]);
}

test "wordLeft/wordRight: jump over separator runs then the word" {
    const s = "/crop 10 20 to end";
    //         0123456789...
    try testing.expectEqual(@as(usize, 12), wordLeft(s, 14)); // inside "to" → start of "to"
    try testing.expectEqual(@as(usize, 9), wordLeft(s, 11)); // start of "20"
    try testing.expectEqual(@as(usize, 0), wordLeft(s, 5)); // from the space back to line start
    try testing.expectEqual(@as(usize, 0), wordLeft(s, 0)); // already home

    try testing.expectEqual(@as(usize, 5), wordRight(s, 0)); // over "/crop" to the space's end... "/crop"
    try testing.expectEqual(@as(usize, 8), wordRight(s, 5)); // over " 10"
    try testing.expectEqual(@as(usize, s.len), wordRight(s, 15)); // "end" → end of line
    try testing.expectEqual(@as(usize, s.len), wordRight(s, s.len)); // already at end
}

test "charLeft / charRight step whole UTF-8 characters" {
    const line = "a\u{e9}\u{1f34b}z"; // 1 + 2 + 4 + 1 bytes
    try testing.expectEqual(@as(usize, 1), charRight(line, 0));
    try testing.expectEqual(@as(usize, 3), charRight(line, 1));
    try testing.expectEqual(@as(usize, 7), charRight(line, 3));
    try testing.expectEqual(@as(usize, 8), charRight(line, 8));
    try testing.expectEqual(@as(usize, 7), charLeft(line, 8));
    try testing.expectEqual(@as(usize, 3), charLeft(line, 7));
    try testing.expectEqual(@as(usize, 1), charLeft(line, 3));
    try testing.expectEqual(@as(usize, 0), charLeft(line, 0));
}
