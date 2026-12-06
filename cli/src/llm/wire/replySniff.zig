//! A reply picture's or clip's type from its leading bytes (llm-providers.md §6.6), among the
//! types providers.json → `replyImages` allows; an MP4 counts only with an `mp4Brands` major brand.
//! Twin of browser/js/llm/replyImages.js's SIGNATURES and `isClipType`.
const std = @import("std");
const providers = @import("../providers.zig");

/// The leading bytes the sniff needs: an MP4's major brand ends at byte 12.
pub const head_len = 12;

/// Each type's leading bytes; null matches any byte (WebP is RIFF, a 4-byte size, then WEBP; MP4 is a
/// box size, then ftyp and a major brand).
const signatures = [_]struct { []const u8, []const ?u8 }{
    .{ "image/png", &.{ 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A } },
    .{ "image/jpeg", &.{ 0xFF, 0xD8, 0xFF } },
    .{ "image/webp", &.{ 'R', 'I', 'F', 'F', null, null, null, null, 'W', 'E', 'B', 'P' } },
    .{ "image/gif", &.{ 'G', 'I', 'F', '8', null, 'a' } },
    .{ "video/mp4", &.{ null, null, null, null, 'f', 't', 'y', 'p' } },
    .{ "video/webm", &.{ 0x1A, 0x45, 0xDF, 0xA3 } },
};

/// The allowed type whose signature `head` starts with, or null.
pub fn sniff(head: []const u8) ?[]const u8 {
    for (signatures) |s| {
        const t, const sig = s;
        if (listed(providers.get().reply_images.mediaTypes, t) and matches(sig, head) and signed(t, head)) return t;
    }
    return null;
}

/// A clip (GIF, MP4, WebM) rather than a still picture (llm-chat §14.6).
pub fn isClipType(media_type: []const u8) bool {
    return listed(providers.get().reply_images.clipTypes, media_type);
}

/// The checks past the fixed bytes: a GIF is 87a or 89a, an MP4's major brand is listed.
fn signed(t: []const u8, head: []const u8) bool {
    if (std.mem.eql(u8, t, "image/gif")) return head[4] == '7' or head[4] == '9';
    if (std.mem.eql(u8, t, "video/mp4")) return head.len >= 12 and listed(providers.get().reply_images.mp4Brands, head[8..12]);
    return true;
}

fn listed(list: []const []const u8, t: []const u8) bool {
    for (list) |a| if (std.mem.eql(u8, a, t)) return true;
    return false;
}

fn matches(sig: []const ?u8, head: []const u8) bool {
    if (head.len < sig.len) return false;
    for (sig, head[0..sig.len]) |want, b| if (want != null and want.? != b) return false;
    return true;
}

const testing = std.testing;

test "sniff: GIF 87a/89a, an MP4 by its listed brand alone, WebM's EBML magic" {
    try testing.expectEqualStrings("image/gif", sniff("GIF89a\x01\x00\x01\x00\x00\x00").?);
    try testing.expectEqualStrings("image/gif", sniff("GIF87a\x01\x00\x01\x00\x00\x00").?);
    try testing.expect(sniff("GIF88a\x01\x00\x01\x00\x00\x00") == null);
    try testing.expectEqualStrings("video/mp4", sniff("\x00\x00\x00\x18ftypisom").?);
    try testing.expect(sniff("\x00\x00\x00\x18ftypheic") == null);
    try testing.expect(sniff("\x00\x00\x00\x14ftypqt  ") == null);
    try testing.expectEqualStrings("video/webm", sniff("\x1a\x45\xdf\xa3\x9f\x42\x86\x81\x01\x42\xf7\x81").?);
    try testing.expect(isClipType("image/gif") and isClipType("video/mp4") and !isClipType("image/png"));
}
