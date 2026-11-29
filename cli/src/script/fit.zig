//! `@fit` (stc-contract §3): the page pick a run carries to its page label and saved layout. It
//! never changes a length — cm, mm and in resolve at the 96 dpi basis under every fit. Twin of
//! pystencil/pystencil/editor/script.py's `_op_fit`.
const std = @import("std");

const core = @import("../core.zig");
const scriptCore = @import("core.zig");

/// What one FIT op names, in the table's spelling; a null anchor keeps the current one.
pub const Pick = struct { mode: [:0]const u8, anchor: ?[:0]const u8 };

pub const Fit = struct {
    mode: [:0]const u8 = core.pageFit.default_fit,
    anchor: [:0]const u8 = core.pageFit.default_anchor,

    pub fn with(self: Fit, pick: Pick) Fit {
        return .{ .mode = pick.mode, .anchor = pick.anchor orelse self.anchor };
    }
};

/// Op `i` as the pick it names — null for an op that is no FIT, or a mode the table lacks.
pub fn pickOf(script: scriptCore.Script, i: u32) ?Pick {
    const op = script.op(i) orelse return null;
    if (op.kind != .fit) return null;
    const mode = core.pageFit.fitName(script.opStr(i, 0)) orelse return null;
    return .{ .mode = mode, .anchor = core.pageFit.anchorName(script.opStr(i, 1)) };
}

const testing = std.testing;

test "a fit keeps the anchor it is not given" {
    var s = try scriptCore.Script.parse("@source a.png:\n  @fit placePortrait bottomLeft\n  @fit fitLandscape\n");
    defer s.deinit();
    const placed = (Fit{}).with(pickOf(s, 1).?);
    try testing.expectEqualStrings("placePortrait", placed.mode);
    try testing.expectEqualStrings("bottomLeft", placed.anchor);
    const fitted = placed.with(pickOf(s, 2).?);
    try testing.expectEqualStrings("fitLandscape", fitted.mode);
    try testing.expectEqualStrings("bottomLeft", fitted.anchor);
    try testing.expect(pickOf(s, 0) == null);
}
