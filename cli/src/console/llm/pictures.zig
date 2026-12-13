//! A reply's pictures and clips at the console (llm-chat.md §14.5–§14.6): each kept one written as it
//! came to the working directory under its §14.3 name made free and the `--confine-output` rule,
//! measured from its header (past `replyImages.maxSide` or `maxPixels` it is dropped), and held for `/picture`
//! until the next pictured reply. Twins: mcp/src/server/tools/prompt/pictures.rs, pystencil's llm/pictures.py.
const std = @import("std");
const llm = @import("../../llm.zig");
const logo = @import("../../app/logo.zig");
const confine = @import("../../safety/confine.zig");
const header = @import("../../imageHeader/sniff.zig");
const clipSize = @import("../../imageHeader/clipSize.zig");
const video = @import("../../media/video.zig");
const inert = @import("../render/inert.zig");
const Session = @import("../session.zig").Session;
const plan = @import("plan.zig");

/// §14.3 when nothing is open.
pub const generated_image = "Generated image";
/// Free names tried per picture before the write gives up.
pub const max_suffix = 1000;

/// A clip whose container header names no frame size has `width` and `height` 0.
pub const Picture = struct { path: []u8, bytes: []u8, media_type: []const u8, width: u32, height: u32, clip: bool = false };

/// The last pictured reply's pictures (owned), and the base name they came from ("" = nothing).
pub const Held = struct {
    items: std.ArrayList(Picture) = .empty,
    from_buf: [128]u8 = undefined,
    from_len: usize = 0,

    pub fn deinit(self: *Held, gpa: std.mem.Allocator) void {
        self.clear(gpa);
        self.items.deinit(gpa);
    }

    pub fn clear(self: *Held, gpa: std.mem.Allocator) void {
        for (self.items.items) |p| {
            gpa.free(p.path);
            gpa.free(p.bytes);
        }
        self.items.clearRetainingCapacity();
        self.from_len = 0;
    }

    pub fn from(self: *const Held) []const u8 {
        return self.from_buf[0..self.from_len];
    }

    /// §14.3: `<from> (generated)`, or `Generated image` when nothing was open.
    pub fn name(self: *const Held, buf: []u8) []const u8 {
        if (self.from_len == 0) return generated_image;
        return std.fmt.bufPrint(buf, "{s} (generated)", .{self.from()}) catch generated_image;
    }
};

/// The base name of what is open (a project's name or an image's file name), "" for nothing:
/// the last path or URL-path segment without its extension, with no separator or control byte.
pub fn baseOf(buf: []u8, label: ?[]const u8) []const u8 {
    var s = label orelse return "";
    if (std.mem.indexOf(u8, s, "://")) |i| {
        s = s[i + 3 ..];
        s = if (std.mem.indexOfScalar(u8, s, '/')) |j| s[j..] else "";
    }
    s = s[0 .. std.mem.indexOfAny(u8, s, "?#") orelse s.len];
    s = std.mem.trimEnd(u8, s, "/\\");
    if (std.mem.lastIndexOfAny(u8, s, "/\\")) |i| s = s[i + 1 ..];
    if (std.mem.lastIndexOfScalar(u8, s, '.')) |i| if (i != 0) {
        s = s[0..i];
    };
    var n: usize = 0;
    for (s) |c| {
        if (c < 0x20 or c == 0x7f or c == ':') continue;
        if (n == buf.len) {
            // Full inside a UTF-8 sequence: the bytes of the character that did not fit go with it.
            if (c & 0xC0 == 0x80) {
                while (n > 0 and buf[n - 1] & 0xC0 == 0x80) n -= 1;
                n -|= 1;
            }
            break;
        }
        buf[n] = c;
        n += 1;
    }
    return std.mem.trim(u8, buf[0..n], " .");
}

pub fn extension(media_type: []const u8) []const u8 {
    const exts = [_][2][]const u8{ .{ "image/jpeg", "jpg" }, .{ "image/webp", "webp" }, .{ "image/gif", "gif" }, .{ "video/mp4", "mp4" }, .{ "video/webm", "webm" } };
    for (exts) |e| if (std.mem.eql(u8, media_type, e[0])) return e[1];
    return "png";
}

/// The `wrote` line: the frame size when known (a clip's container may not say).
pub fn sayWrote(p: Picture) void {
    var b: inert.Buf = undefined;
    if (p.width == 0) return logo.print("wrote {s}\n", .{inert.name(&b, p.path)});
    logo.print("wrote {s} ({d}x{d})\n", .{ inert.name(&b, p.path), p.width, p.height });
}

/// What opening or saving `p` acts on (§14.6): a picture's own bytes, else a clip's first frame as
/// PNG through ffmpeg, which `owned` holds for the caller to free.
pub const Still = struct { bytes: []const u8, media_type: []const u8, owned: ?[]u8 = null };

pub fn still(gpa: std.mem.Allocator, io: std.Io, p: Picture) !Still {
    if (!p.clip) return .{ .bytes = p.bytes, .media_type = p.media_type };
    const png = try video.extractFrame(gpa, io, p.path, 0);
    return .{ .bytes = png, .media_type = "image/png", .owned = png };
}

/// Why a clip gave no frame, for the line that says so.
pub fn whyNoFrame(e: anyerror) []const u8 {
    if (e == video.Error.FfmpegMissing) return "ffmpeg is not on PATH";
    if (e == video.Error.FfmpegFailed) return "ffmpeg could not read it";
    return @errorName(e);
}

/// §14: one line however many were dropped, its count spelled per case.
pub fn sayDropped(n: usize) void {
    if (n == 1) logo.note("1 picture from the model was dropped (unsupported or too large)\n", .{});
    if (n > 1) logo.note("{d} pictures from the model were dropped (unsupported or too large)\n", .{n});
}

/// A text reply: its plan runs (none when the reply is pictures alone, §14), then its pictures are kept.
pub fn answer(session: *Session, io: std.Io, raw: []const u8, turn_text: []const u8, got: *const llm.ReplyPictures, from: []const u8, first_round: bool) !plan.Outcome {
    const alone = got.images.items.len != 0 and std.mem.trim(u8, raw, " \t\r\n").len == 0;
    const outcome: plan.Outcome = if (alone) .done else try plan.runPlanOutcome(session, io, raw, turn_text);
    keep(session, io, got, from, first_round);
    return outcome;
}

/// A reply's kept pictures: written, reported and held, the earlier reply's let go. Round 2 of a
/// §7 turn adds to round 1's. `from` is what was open when the turn began.
pub fn keep(session: *Session, io: std.Io, got: *const llm.ReplyPictures, from: []const u8, first_round: bool) void {
    const held = &session.reply_pictures;
    if (first_round or got.images.items.len != 0) {
        if (first_round) held.clear(session.gpa);
        held.from_len = @min(from.len, held.from_buf.len);
        @memcpy(held.from_buf[0..held.from_len], from[0..held.from_len]);
    }
    var dropped = got.dropped;
    var nb: [160]u8 = undefined;
    const stem = held.name(&nb);
    for (got.images.items) |img| {
        const shown = write(session.gpa, io, std.Io.Dir.cwd(), stem, img) catch |e| {
            if (e == error.Unmeasured) dropped += 1 else logo.err("could not write the picture ({s})\n", .{@errorName(e)});
            continue;
        };
        held.items.append(session.gpa, shown) catch {
            session.gpa.free(shown.path);
            session.gpa.free(shown.bytes);
            continue;
        };
        sayWrote(shown);
    }
    sayDropped(dropped);
}

/// Decode, measure and write one picture or clip at `<stem>.<ext>` (else `<stem> 2.<ext>`, …) inside
/// `dir`, never replacing a file nor writing through a link out of it.
pub fn write(gpa: std.mem.Allocator, io: std.Io, dir: std.Io.Dir, stem: []const u8, img: llm.ReplyImage) !Picture {
    const bytes = try llm.decodeReplyImage(gpa, img.data);
    errdefer gpa.free(bytes);
    const clip = llm.isReplyClip(img.media_type);
    const size: clipSize.Size = if (clip) clipSize.frameSize(img.media_type, bytes) orelse .{ .width = 0, .height = 0 } else if (header.sniff(bytes)) |s|
        .{ .width = s.width, .height = s.height }
    else
        return error.Unmeasured;
    if (llm.pastReplyImageSize(size.width, size.height)) return error.Unmeasured;
    const path = try createFree(gpa, io, dir, stem, extension(img.media_type), bytes);
    return .{ .path = path, .bytes = bytes, .media_type = img.media_type, .width = size.width, .height = size.height, .clip = clip };
}

/// Create `<stem>.<ext>` or the first free `<stem> N.<ext>` in `dir` holding `bytes`; its path (owned).
pub fn createFree(gpa: std.mem.Allocator, io: std.Io, dir: std.Io.Dir, stem: []const u8, ext: []const u8, bytes: []const u8) ![]u8 {
    for (1..max_suffix + 1) |n| {
        const path = if (n == 1) try gpa.print("{s}.{s}", .{ stem, ext }) else try gpa.print("{s} {d}.{s}", .{ stem, n, ext });
        errdefer gpa.free(path);
        if (confine.hasParentTraversal(path) or confine.escapes(io, dir, path)) return error.UnsafeOutputPath;
        const file = dir.createFile(io, path, .{ .exclusive = true }) catch |e| switch (e) {
            error.PathAlreadyExists => {
                gpa.free(path);
                continue;
            },
            else => return e,
        };
        defer file.close(io);
        file.writeStreamingAll(io, bytes) catch |e| {
            dir.deleteFile(io, path) catch {};
            return e;
        };
        return path;
    }
    return error.NoFreeName;
}

const testing = std.testing;

test "baseOf: a path's or a URL path's last segment without its extension, else nothing" {
    var b: [128]u8 = undefined;
    try testing.expectEqualStrings("cat", baseOf(&b, "photos/cat.png"));
    try testing.expectEqualStrings("cat", baseOf(&b, "https://host.test/a/cat.jpg?x=1#y"));
    try testing.expectEqualStrings("", baseOf(&b, "https://host.test/"));
    try testing.expectEqualStrings("", baseOf(&b, null));
    try testing.expectEqualStrings("My Project", baseOf(&b, "My Project"));
    // 129 bytes: the cut falls inside the last é, which goes whole; at 130 it falls between two.
    var long: [130]u8 = undefined;
    for (0..64) |i| @memcpy(long[1 + 2 * i ..][0..2], "é");
    long[0] = 'a';
    const cut = baseOf(&b, long[0..129]);
    try testing.expectEqual(@as(usize, 127), cut.len);
    try testing.expect(std.unicode.utf8ValidateSlice(cut));
    for (0..65) |i| @memcpy(long[2 * i ..][0..2], "é");
    try testing.expectEqual(@as(usize, 128), baseOf(&b, &long).len);
}

test "createFree: the name, then `name 2`, never replacing a file" {
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    const a = testing.allocator;
    const io = testing.io;
    const p1 = try createFree(a, io, tmp.dir, "cat (generated)", "png", "one");
    defer a.free(p1);
    const p2 = try createFree(a, io, tmp.dir, "cat (generated)", "png", "two");
    defer a.free(p2);
    try testing.expectEqualStrings("cat (generated).png", p1);
    try testing.expectEqualStrings("cat (generated) 2.png", p2);
    var buf: [8]u8 = undefined;
    try testing.expectEqualStrings("one", try tmp.dir.readFile(io, p1, &buf));
}
