//! Frame pins for the nine secret skins: the gold echo of the typed word, the skin going on
//! (its logo art, colours and the terminal's own OSC 10/11), a second of its idle animation
//! on the 80 ms clock, and the word again taking it off (OSC 110/111 hands the colours back).
const std = @import("std");
const fx = @import("fx_harness.zig");
const skin = @import("../../src/app/skin.zig");
const testing = std.testing;

/// One skin's life: typed on, `beats` idle frames, typed off.
fn skinPin(comptime word: []const u8, beats: usize) !void {
    var rig: fx.Rig = undefined;
    try rig.start(testing.allocator, 24, 80);
    defer rig.deinit();
    try rig.typeLine("/" ++ word);
    rig.dumpLines("header on", rig.scr.header.items);
    rig.mark("idle");
    rig.idle(beats);
    try rig.typeLine("/" ++ word);
    rig.dumpLines("header off", rig.scr.header.items);
    try rig.expectPin("skin-" ++ word);
}

/// Every secret word and the idle frames its pin holds: three for a loop that shows in three, more
/// where the animation needs longer to come round.
const skins = [_]struct { word: []const u8, beats: usize }{
    .{ .word = "mranderson", .beats = 3 }, // the matrix, its rain and the terminal's colours
    .{ .word = "theverybluescreen", .beats = 3 }, // the blue screen and its title bar
    .{ .word = "sunafterrain", .beats = 3 }, // the rainbow
    .{ .word = "theyareinthetrees", .beats = 14 }, // fruit for letters
    .{ .word = "meow", .beats = 14 }, // the cat in the logo
    .{ .word = "pieday", .beats = 14 }, // the P and its pies
    .{ .word = "bifrost", .beats = 14 }, // the M and the sliding rainbow
    .{ .word = "fairylight", .beats = 14 }, // a bulb lights with the recolour wipe
    .{ .word = "bewisenovice", .beats = 3 }, // the tape-loader blue and its LOAD line
};

test "fx pins: each secret skin on, idling and off, one pin per word" {
    inline for (skins) |s| try skinPin(s.word, s.beats);
    try testing.expectEqual(skins.len, std.enums.values(skin.Skin).len - 1); // every skin is pinned
}

test "fx pins: one skin straight onto another, then /theme takes it off" {
    var rig: fx.Rig = undefined;
    try rig.start(testing.allocator, 24, 80);
    defer rig.deinit();
    try rig.typeLine("/meow");
    try rig.typeLine("/mranderson");
    try rig.typeLine("/theme default");
    try rig.expectPin("skin-switch");
}
