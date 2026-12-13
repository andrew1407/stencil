//! Where a long input sits on screen, in display columns (`scan.cellWidth`: a wide glyph two, a
//! combining mark none): how many rows it wraps onto, which slice of it a row shows, the cursor's
//! row and column, and how Up/Down walk those rows before handing back to history.
const std = @import("std");
const scan = @import("../render/ansi/scan.zig");
const testing = std.testing;

/// The tallest the wrapped input block can grow (screen.maxPromptRows clamps to this too).
pub const max_prompt_rows = 8;

/// A place in the wrapped block: its row, and the columns used before it on that row.
pub const At = struct { row: usize = 0, col: usize = 0 };

fn width(line: []const u8, i: usize) usize {
    return scan.cellWidth(line, i);
}

fn next(line: []const u8, i: usize) usize {
    return i + @min(scan.utf8Len(line[i]), line.len - i);
}

/// A glyph `w` columns wide placed at `at`: one that would pass its row's edge opens the next row,
/// unless the row is still empty (a glyph wider than a row keeps it alone).
fn place(at: *At, w: usize, first: usize, cols: usize) void {
    const avail = if (at.row == 0) first else cols;
    if (at.col != 0 and at.col + w > avail) at.* = .{ .row = at.row + 1 };
    at.col += w;
}

/// The display columns `text` takes.
pub fn columns(text: []const u8) usize {
    var n: usize = 0;
    var i: usize = 0;
    while (i < text.len) : (i = next(text, i)) n += width(text, i);
    return n;
}

/// How many rows `line` occupies when the first row holds `first` columns and the rest hold `cols`.
/// Always at least 1 (an empty line still owns its row).
pub fn wrappedRows(line: []const u8, first: usize, cols: usize) usize {
    var at: At = .{};
    var i: usize = 0;
    while (i < line.len) : (i = next(line, i)) place(&at, width(line, i), first, cols);
    return at.row + 1;
}

/// Where the cursor at byte `pos` stands: the row the glyph under it (one column at the end) would
/// be drawn on, and the column it starts at.
pub fn cursorAt(line: []const u8, pos: usize, first: usize, cols: usize) At {
    var at: At = .{};
    var i: usize = 0;
    while (i < pos) : (i = next(line, i)) place(&at, width(line, i), first, cols);
    const w = if (pos < line.len) @max(width(line, pos), 1) else 1;
    place(&at, w, first, cols);
    at.col -= w;
    return at;
}

/// Byte offset into `line` where wrapped row `idx` begins; `line.len` past the last row.
pub fn rowStart(line: []const u8, idx: usize, first: usize, cols: usize) usize {
    if (idx == 0) return 0;
    var at: At = .{};
    var i: usize = 0;
    while (i < line.len) : (i = next(line, i)) {
        place(&at, width(line, i), first, cols);
        if (at.row == idx) return i;
    }
    return line.len;
}

/// The slice of `line` shown on wrapped row `idx` (0-based).
pub fn rowSlice(line: []const u8, idx: usize, first: usize, cols: usize) []const u8 {
    return line[rowStart(line, idx, first, cols)..rowStart(line, idx + 1, first, cols)];
}

/// Where the cursor lands after moving one wrapped row up (`up`) or down, keeping the SCREEN column —
/// row 0 is indented by the prompt. Null when there is no such row, so Up/Down fall back to history.
pub fn rowMove(line: []const u8, pos: usize, prompt_len: usize, first: usize, cols: usize, up: bool) ?usize {
    const rows = wrappedRows(line, first, cols);
    if (rows == 1) return null;
    const cur = cursorAt(line, pos, first, cols);
    if (up and cur.row == 0) return null;
    if (!up and cur.row + 1 >= rows) return null;
    const target = if (up) cur.row - 1 else cur.row + 1;
    const screen_col = cur.col + if (cur.row == 0) prompt_len else 0;
    const want = screen_col -| (if (target == 0) prompt_len else 0);
    var i = rowStart(line, target, first, cols);
    const end = rowStart(line, target + 1, first, cols);
    var col: usize = 0;
    while (i < end and col + width(line, i) <= want) : (i = next(line, i)) col += width(line, i);
    return i;
}

test "rowMove: Up/Down walk a wrapped line's rows, then hand back to history" {
    // Geometry: prompt "> " (2 cols), a 10-col first row, 12-col continuation rows. The line
    // is 30 columns, so it occupies rows [0..10), [10..22), [22..30) — three rows.
    const line = "abcdefghijklmnopqrstuvwxyz0123";
    const first: usize = 10;
    const cols: usize = 12;
    const pl: usize = 2;

    try testing.expectEqual(@as(?usize, null), rowMove(line, 3, pl, first, cols, true));
    try testing.expectEqual(@as(?usize, null), rowMove(line, 27, pl, first, cols, false));
    try testing.expectEqual(@as(?usize, null), rowMove(line[0..8], 4, pl, first, cols, true));
    try testing.expectEqual(@as(?usize, null), rowMove(line[0..8], 4, pl, first, cols, false));

    // Down from row 0 keeps the SCREEN column: offset 3 sits at column 2+3=5, so row 1 takes 5.
    try testing.expectEqual(@as(?usize, 15), rowMove(line, 3, pl, first, cols, false));
    try testing.expectEqual(@as(?usize, 3), rowMove(line, 15, pl, first, cols, true));
    try testing.expectEqual(@as(?usize, 27), rowMove(line, 15, pl, first, cols, false));
    // A column past the end of the last row clamps to the end of the line, never past it.
    try testing.expectEqual(@as(?usize, 30), rowMove(line, 21, pl, first, cols, false));
    // Coming back up onto row 0, the prompt's own columns are not walkable: column 1 is offset 0.
    try testing.expectEqual(@as(?usize, 0), rowMove(line, 10, pl, first, cols, true));
}

test "wrappedRows / rowSlice: the input flows onto as many rows as it needs" {
    const line = "0123456789abcdefghijklmnopqrstuvwxyz";
    try testing.expectEqual(@as(usize, 1), wrappedRows("", 10, 20));
    try testing.expectEqual(@as(usize, 1), wrappedRows(line[0..10], 10, 20));
    try testing.expectEqual(@as(usize, 2), wrappedRows(line[0..11], 10, 20));
    try testing.expectEqual(@as(usize, 2), wrappedRows(line[0..30], 10, 20));
    try testing.expectEqual(@as(usize, 3), wrappedRows(line[0..31], 10, 20));
    try testing.expectEqualStrings("0123456789", rowSlice(line, 0, 10, 8));
    try testing.expectEqualStrings("abcdefgh", rowSlice(line, 1, 10, 8));
    try testing.expectEqualStrings("ijklmnop", rowSlice(line, 2, 10, 8));
    try testing.expectEqualStrings("", rowSlice(line, 9, 10, 8));
}

test "wide glyphs take two columns and never split across rows; combining marks take none" {
    const wide = "日本語の文"; // five 2-column glyphs, 3 bytes each
    try testing.expectEqual(@as(usize, 10), columns(wide));
    // A 5-column first row holds two of them; the third would pass its edge, so it opens row 1.
    try testing.expectEqualStrings("日本", rowSlice(wide, 0, 5, 4));
    try testing.expectEqualStrings("語の", rowSlice(wide, 1, 5, 4));
    try testing.expectEqualStrings("文", rowSlice(wide, 2, 5, 4));
    try testing.expectEqual(@as(usize, 3), wrappedRows(wide, 5, 4));
    try testing.expectEqual(At{ .row = 1, .col = 2 }, cursorAt(wide, 9, 5, 4));
    const marked = "e\u{301}e\u{301}e\u{301}"; // three é, each a base and a combining acute
    try testing.expectEqual(@as(usize, 3), columns(marked));
    try testing.expectEqual(@as(usize, 1), wrappedRows(marked, 3, 3));
    try testing.expectEqual(At{ .row = 0, .col = 2 }, cursorAt(marked, 6, 3, 3));
    // Down from column 2 of row 0 onto a wide row lands on a glyph boundary, never half a glyph.
    try testing.expectEqual(@as(?usize, 7), rowMove("abcd日本語", 3, 0, 4, 4, false));
}
