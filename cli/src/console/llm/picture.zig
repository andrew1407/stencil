//! `/picture` (llm-chat.md §14.5–§14.6): the last reply's pictures and clips listed by number; `open
//! [n]` is *Open & replace* (the picture, or a clip's first frame, becomes the working image);
//! `save [n] [local|server|host]` is *Save a copy* — a new project at that destination.
//! Twin: pystencil's cli/commands/picture.py.
const std = @import("std");
const image = @import("../../media/image.zig");
const logo = @import("../../app/logo.zig");
const pair = @import("../../pair/pair.zig");
const project = @import("../../project.zig");
const server = @import("../../server/client.zig");
const inert = @import("../render/inert.zig");
const ui = @import("../ui.zig");
const remoteEvents = @import("../remoteEvents.zig");
const session_mod = @import("../session.zig");
const Session = session_mod.Session;
const pictures = @import("pictures.zig");
const header = @import("../../imageHeader/sniff.zig");
const llm = @import("../../llm.zig");

pub const usage = "picture takes 'open [n]' or 'save [n] [local|server|host]' — e.g. '/picture save 2 server'\n";

pub const Dest = enum { local, server, host };

pub const Args = struct { verb: enum { list, open, save }, n: usize = 1, dest: ?Dest = null };

/// The grammar alone, so it is tested without a session; null is a usage error.
pub fn parse(arg: []const u8) ?Args {
    var it = std.mem.tokenizeAny(u8, arg, " \t");
    const word = it.next() orelse return .{ .verb = .list };
    var out: Args = if (std.ascii.eqlIgnoreCase(word, "open")) .{ .verb = .open } else if (std.ascii.eqlIgnoreCase(word, "save")) .{ .verb = .save } else return null;
    while (it.next()) |t| {
        if (std.fmt.parseInt(usize, t, 10)) |n| {
            if (n == 0) return null;
            out.n = n;
        } else |_| {
            if (out.verb != .save or out.dest != null) return null;
            out.dest = std.meta.stringToEnum(Dest, t) orelse return null;
        }
    }
    return out;
}

pub fn doPicture(session: *Session, io: std.Io, arg: []const u8) !void {
    const a = parse(arg) orelse return logo.err(usage, .{});
    const held = &session.reply_pictures;
    if (held.items.items.len == 0) return logo.note("the last reply carried no picture\n", .{});
    if (a.verb == .list) {
        for (held.items.items, 1..) |p, n| {
            var b: inert.Buf = undefined;
            const kind = if (p.clip) "clip" else "picture";
            if (p.width == 0) logo.print("  {d}. {s} ({s})\n", .{ n, inert.name(&b, p.path), kind }) else logo.print("  {d}. {s} ({d}x{d}, {s})\n", .{ n, inert.name(&b, p.path), p.width, p.height, kind });
        }
        return;
    }
    if (a.n > held.items.items.len) return logo.err("there is no picture {d} — the last reply carried {d}\n", .{ a.n, held.items.items.len });
    const st = pictures.still(session.gpa, io, held.items.items[a.n - 1]) catch |e|
        return logo.err("could not take a frame from the clip ({s})\n", .{pictures.whyNoFrame(e)});
    defer if (st.owned) |o| session.gpa.free(o);
    const pic = stillPicture(held.items.items[a.n - 1], st) catch |e|
        return logo.err("could not take a frame from the clip ({s})\n", .{if (e == error.TooLarge) "its frame is over the reply picture size" else "ffmpeg wrote no image"});
    if (a.verb == .open) return open(session, pic);
    var nb: [160]u8 = undefined;
    const name = held.name(&nb);
    var db: [200]u8 = undefined;
    const desc = if (held.from_len == 0) "" else std.fmt.bufPrint(&db, "Generated from \"{s}\"", .{held.from()}) catch "";
    const dest = a.dest orelse home(session);
    if (dest == .local) return saveLocal(session, io, pic, name, desc);
    const client = (if (dest == .server) serverClient(session) else hostClient(session)) orelse
        return logo.err("no {s} is live — '/picture save {d} local' saves it here\n", .{ @tagName(dest), a.n });
    saveRemote(session, client, pic, name, desc) catch |e| logo.err("could not save the picture ({s})\n", .{@errorName(e)});
}

/// The picture `/picture open` and `save` act on: itself, or a clip's frame measured from its PNG
/// and held to `replyImages.maxSide` and `maxPixels` as a picture is (§6.6: a clip by its frame size).
fn stillPicture(p: pictures.Picture, st: pictures.Still) error{ NoImage, TooLarge }!pictures.Picture {
    const png = st.owned orelse return p;
    const size = header.sniff(png) orelse return error.NoImage;
    if (llm.pastReplyImageSize(size.width, size.height)) return error.TooLarge;
    var out = p;
    out.bytes = png;
    out.media_type = st.media_type;
    out.width = size.width;
    out.height = size.height;
    out.clip = false;
    return out;
}

/// The working project's home: its server or host when it came from one, else local.
fn home(session: *Session) Dest {
    const url = session.remote_url orelse return .local;
    if (session.remote_id == null) return .local;
    return if (pair.isPairAddress(url)) .host else .server;
}

/// The working project's server, else the first connected one; never a paired host.
fn serverClient(session: *Session) ?*server.Client {
    if (session.remote_url) |u| if (!pair.isPairAddress(u)) if (session.findServer(u)) |c| return c;
    for (session.servers.items) |*c| if (!pair.isPairAddress(c.base)) return c;
    return null;
}

/// The host this console is a guest of, while the link is up.
fn hostClient(session: *Session) ?*server.Client {
    const p = session.pair.pairing orelse return null;
    const st = p.status();
    if (st.state != .joined) return null;
    return session.findServer(st.address());
}

fn open(session: *Session, pic: pictures.Picture) !void {
    const fmt: image.Format = if (std.mem.eql(u8, pic.media_type, "image/jpeg")) .jpeg else .png;
    const had = session.hasImage();
    var keep_label: ?[]u8 = null;
    defer if (keep_label) |l| session.gpa.free(l);
    var keep_path: ?[]u8 = null;
    defer if (keep_path) |p| session.gpa.free(p);
    if (had) {
        keep_label = if (session.label) |l| try session.gpa.dupe(u8, l) else null;
        keep_path = if (session.project_path) |p| try session.gpa.dupe(u8, p) else null;
    }
    // The picture and its source go to loadImage, which frees both when it fails: nothing may fail between.
    const img = image.decode(session.gpa, pic.bytes) catch |e|
        return logo.err("could not open the picture ({s})\n", .{@errorName(e)});
    const src = session.gpa.dupe(u8, pic.bytes) catch |e| return session_mod.freeImg(session.gpa, img, e);
    const temp = had and session.temp;
    try session.loadImage(img, keep_label orelse pic.path, temp, fmt, src);
    if (keep_path) |p| try session.setProjectPath(p);
    if (had) remoteEvents.markDirty(session);
    ui.redraw(session);
}

fn saveLocal(session: *Session, io: std.Io, pic: pictures.Picture, name: []const u8, desc: []const u8) !void {
    const gpa = session.gpa;
    const dir = std.Io.Dir.cwd();
    var sb: [180]u8 = undefined;
    const stem = freeLocal(io, dir, name, &sb) orelse return logo.err("no free name for '{s}' here\n", .{name});
    const layout = try gpa.print("{{\"imageWidth\":{d},\"imageHeight\":{d},\"lines\":[]}}", .{ pic.width, pic.height });
    defer gpa.free(layout);
    const bundle = try project.build(gpa, .{
        .name = stem,
        .description = desc,
        .image_bytes = pic.bytes,
        .image_ext = pictures.extension(pic.media_type),
        .image_w = pic.width,
        .image_h = pic.height,
        .layout_json = layout,
    });
    defer gpa.free(bundle);
    const path = pictures.createFree(gpa, io, dir, stem, "stencil", bundle) catch |e|
        return logo.err("could not write the project ({s})\n", .{@errorName(e)});
    defer gpa.free(path);
    var b: inert.Buf = undefined;
    logo.print("wrote {s} (project)\n", .{inert.name(&b, path)});
}

/// `name`, else the first `name N` with no `.stencil` of that name in `dir`.
fn freeLocal(io: std.Io, dir: std.Io.Dir, name: []const u8, buf: []u8) ?[]const u8 {
    var pb: [200]u8 = undefined;
    for (1..pictures.max_suffix + 1) |n| {
        const stem = (if (n == 1) std.fmt.bufPrint(buf, "{s}", .{name}) else std.fmt.bufPrint(buf, "{s} {d}", .{ name, n })) catch return null;
        const path = std.fmt.bufPrint(&pb, "{s}.stencil", .{stem}) catch return null;
        dir.access(io, path, .{}) catch return stem;
    }
    return null;
}

fn saveRemote(session: *Session, client: *server.Client, pic: pictures.Picture, name: []const u8, desc: []const u8) !void {
    const infos = try client.listProjectInfos();
    defer server.freeProjectList(session.gpa, infos);
    var sb: [180]u8 = undefined;
    const free = freeRemote(infos, name, &sb) orelse return error.NoFreeName;
    const id = try client.createProject(free, "");
    defer session.gpa.free(id);
    // A failed save takes its new server project back; a host refuses a guest's delete (pair-contract §6).
    errdefer if (!pair.isPairAddress(client.base)) client.deleteProject(id) catch {};
    try client.uploadFile(id, "original", pic.bytes, pictures.extension(pic.media_type), pic.width, pic.height);
    if (desc.len != 0) try client.updateProjectDescription(id, desc, try client.getProjectVersion(id));
    var b: inert.Buf = undefined;
    const where = if (pair.isPairAddress(client.base)) session.pair.hostName() else client.base;
    logo.print("saved project \"{s}\" to {s}\n", .{ inert.name(&b, free), where });
}

/// `freeProjectName`: `name`, else the first `name N` no project on the server holds.
fn freeRemote(infos: []const server.ProjectInfo, name: []const u8, buf: []u8) ?[]const u8 {
    outer: for (1..pictures.max_suffix + 1) |n| {
        const cand = (if (n == 1) std.fmt.bufPrint(buf, "{s}", .{name}) else std.fmt.bufPrint(buf, "{s} {d}", .{ name, n })) catch return null;
        for (infos) |i| if (std.mem.eql(u8, i.name, cand)) continue :outer;
        return cand;
    }
    return null;
}

const testing = std.testing;

test "parse: the bare list, open/save with a number and a destination, else a usage error" {
    try testing.expectEqual(@as(?Args, .{ .verb = .list }), parse(""));
    try testing.expectEqual(@as(?Args, .{ .verb = .open, .n = 2 }), parse("open 2"));
    try testing.expectEqual(@as(?Args, .{ .verb = .save, .n = 1, .dest = .server }), parse("save server"));
    try testing.expectEqual(@as(?Args, .{ .verb = .save, .n = 3, .dest = .host }), parse("SAVE 3 host"));
    try testing.expect(parse("open server") == null);
    try testing.expect(parse("save 0") == null);
    try testing.expect(parse("frobnicate") == null);
    try testing.expect(parse("save local server") == null);
}

test "freeRemote: the destination's own rule, `name`, `name 2`, …" {
    var empty: [0][]u8 = .{};
    var n1 = "cat (generated)".*;
    var n2 = "cat (generated) 2".*;
    const infos = [_]server.ProjectInfo{
        .{ .name = &n1, .created_at = 0, .updated_at = 0, .expires_at = 0, .w = 0, .h = 0, .color = &.{}, .description = &.{}, .keywords = &empty },
        .{ .name = &n2, .created_at = 0, .updated_at = 0, .expires_at = 0, .w = 0, .h = 0, .color = &.{}, .description = &.{}, .keywords = &empty },
    };
    var b: [64]u8 = undefined;
    try testing.expectEqualStrings("cat (generated) 3", freeRemote(&infos, "cat (generated)", &b).?);
    try testing.expectEqualStrings("dog", freeRemote(&infos, "dog", &b).?);
}

test "a clip's frame over replyImages.maxSide or maxPixels is refused where it is taken" {
    const clip: pictures.Picture = .{ .path = &.{}, .bytes = &.{}, .media_type = "video/mp4", .width = 0, .height = 0, .clip = true };
    const head = "\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR";
    var wide = (head ++ "\x00\x00\x20\x01\x00\x00\x00\x10" ++ "\x08\x06\x00\x00\x00").*; // 8193x16
    try testing.expectError(error.TooLarge, stillPicture(clip, .{ .bytes = &wide, .media_type = "image/png", .owned = &wide }));
    var fits = (head ++ "\x00\x00\x20\x00\x00\x00\x00\x10" ++ "\x08\x06\x00\x00\x00").*; // 8192x16
    const got = try stillPicture(clip, .{ .bytes = &fits, .media_type = "image/png", .owned = &fits });
    try testing.expectEqual(@as(u32, 8192), got.width);
    try testing.expect(!got.clip);
    try testing.expectError(error.NoImage, stillPicture(clip, .{ .bytes = "", .media_type = "image/png", .owned = &.{} }));
}
