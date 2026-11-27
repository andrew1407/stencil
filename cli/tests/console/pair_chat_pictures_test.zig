//! A shared chat's pictures between consoles (contracts/pair/pair-contract.md §6c): a guest saves each
//! entry's pictures inside its working directory and says which the host no longer holds, sends its
//! staged uploads with its words, and a host answers a guest's pictures, naming how many came with it.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const boundary = @import("../../src/console/handlers/pair/boundary.zig");
const pictures = @import("../../src/console/handlers/pair/pictures.zig");
const guestRig = @import("pair_guest_test.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

const png = "\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR\x00\x00\x00\x10\x00\x00\x00\x0cnot-decoded";

/// Runs the guest's prompt boundary until `cap` says `want`, five seconds at most.
fn untilSaid(r: *guestRig.Rig, io: std.Io, cap: *Capture, want: []const u8) !void {
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (std.mem.indexOf(u8, cap.text(), want) == null) {
        _ = boundary.poll(&r.session, io);
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 5000) return error.Timeout;
        try io.sleep(.fromMilliseconds(10), .awake);
    }
}

test "pair guest: an entry's pictures are saved in the working directory; one the host no longer holds says so" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var r = guestRig.Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    r.session.pair.chat_dir = tmp.dir;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, guestRig.followed);
    r.host.lock();
    r.host.host.?.chat.caps.maxChatImageStore = png.len; // the second picture pushes the first out
    r.host.unlock();
    r.host.shareChat(true, &.{
        .{ .id = 1, .role = .user, .text = "first", .by = "Host Mac", .images = &.{.{ .type = .png, .bytes = png }} },
        .{ .id = 2, .role = .assistant, .text = "second", .images = &.{.{ .type = .png, .bytes = png }} },
    });
    try untilSaid(&r, io, &cap, "picture: " ++ pictures.folder ++ "/2-1.png\n");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "  Host Mac: first\n    picture 1: the host no longer holds it\n") != null);
    const saved = try tmp.dir.readFileAlloc(io, pictures.folder ++ "/2-1.png", a, .unlimited);
    defer a.free(saved);
    try testing.expectEqualStrings(png, saved);
}

test "pair guest: a /prompt while shared sends its staged pictures with its words; one the chat cannot carry stays" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = guestRig.Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, guestRig.followed);
    r.host.shareChat(true, &.{});
    try untilSaid(&r, io, &cap, "shares its assistant chat");

    try r.session.addAttachment("scan.bmp", try a.dupe(u8, "BM not a chat picture"), .bmp, false);
    _ = try console.handle(&r.session, io, "/prompt look");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "'scan.bmp' is not a PNG, JPEG or WebP picture") != null);
    try testing.expect(r.host.takeChatPost(a) == null);
    try testing.expectEqual(@as(usize, 1), r.session.liveAttachments().len);

    r.session.clearAttachments();
    try r.session.addAttachment("shot.png", try a.dupe(u8, png), .png, false);
    _ = try console.handle(&r.session, io, "/prompt look");
    var post = r.host.takeChatPost(a).?;
    defer post.deinit(a);
    r.host.chatPostDone();
    try testing.expectEqualStrings("look", post.text);
    try testing.expectEqual(@as(usize, 1), post.images.len);
    try testing.expectEqualStrings(png, post.images[0].bytes);
    try testing.expectEqual(@as(usize, 0), r.session.liveAttachments().len);
}

test "pair guest: a picture is never saved through a link that leads out, nor as another type" {
    if (@import("builtin").os.tag == .windows) return error.SkipZigTest; // links need privileges there
    const io = testing.io;
    var root = testing.tmpDir(.{});
    defer root.cleanup();
    var away = testing.tmpDir(.{});
    defer away.cleanup();
    var buf: [std.fs.max_path_bytes]u8 = undefined;
    const away_path = buf[0..try away.dir.realPath(io, &buf)];
    try testing.expectError(error.NotThatType, pictures.save(io, root.dir, pictures.folder ++ "/1-1.jpg", .jpeg, png));
    try root.dir.symLink(io, away_path, pictures.folder, .{ .is_directory = true });
    try testing.expectError(error.UnsafeOutputPath, pictures.save(io, root.dir, pictures.folder ++ "/1-1.png", .png, png));
    try testing.expectError(error.FileNotFound, away.dir.access(io, "1-1.png", .{}));
}

fn nextPictured(io: std.Io, base: []const u8) !pair.guestChat.Event {
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (true) {
        if (pair.exchange.takeChat(testing.allocator, base)) |e| {
            if (e.images.len != 0) return e;
            var dropped = e;
            dropped.deinit(testing.allocator);
        }
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 5000) return error.Timeout;
        try io.sleep(.fromMilliseconds(10), .awake);
    }
}

test "pair host: a guest's message with a picture is answered in turn, its line saying so, and the picture is read back" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var host = console.Session{ .gpa = a, .llm_env = .{ .provider = "anthropic" } }; // no key: nothing is sent
    defer host.deinit();
    const guest = try pair.Pairing.create(a, io, "Guest Box", .{});
    defer guest.destroy();
    _ = try console.handle(&host, io, "/blank 40 30 white");
    _ = try console.handle(&host, io, "/pair host");
    _ = try console.handle(&host, io, "/pair chat on");
    const hp = host.pair.pairing.?;
    hp.lock();
    const hid = hp.newId();
    hp.unlock();
    guest.lock();
    const gid = guest.newId();
    guest.unlock();
    try hp.admitLink(.{ .id = hid, .body = .{ .loopback = gid }, .inbox = &guest.inbox }, "s3cret");
    try guest.joinLink(.{ .id = gid, .body = .{ .loopback = hid }, .inbox = &hp.inbox }, "s3cret");
    const t0 = std.Io.Clock.now(.awake, io).toMilliseconds();
    while (guest.status().state != .joined) {
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 5000) return error.Timeout;
        try io.sleep(.fromMilliseconds(10), .awake);
    }
    const base = guest.status().address();
    var client = try server.connect(a, io, base, null);
    defer client.deinit();
    a.free(try client.request(.POST, "/pair/chat", "{\"text\":\"look\",\"images\":[{\"type\":\"image/png\",\"data\":\"iVBORw0KGgoAAAANSUhEUgAAABAAAAAMbm90LWRlY29kZWQ=\"}]}", "application/json"));
    while (std.mem.indexOf(u8, cap.text(), "\"Guest Box\" asks: look (with 1 picture)\n") == null) {
        _ = boundary.poll(&host, io);
        if (std.Io.Clock.now(.awake, io).toMilliseconds() - t0 > 5000) return error.Timeout;
        try io.sleep(.fromMilliseconds(10), .awake);
    }
    var e = try nextPictured(io, base);
    defer e.deinit(a);
    try testing.expectEqualStrings("look", e.text);
    const route = try std.fmt.allocPrint(a, "/pair/chat/images/{s}", .{e.images[0].id()});
    defer a.free(route);
    const bytes = try client.request(.GET, route, null, null);
    defer a.free(bytes);
    try testing.expectEqualStrings(png, bytes);
    try testing.expect(host.liveAttachments().len == 0);
}

test "pair guest: saved pictures stay within the store's bytes, the oldest file deleted, a re-save counted once" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var saved: pictures.Saved = .{};
    defer saved.deinit(a);
    const half = (pair.config.Caps{}).maxChatImageStore / 2;
    for ([_][]const u8{ "a.png", "b.png", "b.png", "c.png" }) |path| {
        try saved.make(a, io, tmp.dir, path, half);
        try tmp.dir.writeFile(io, .{ .sub_path = path, .data = "x" });
    }
    try testing.expectEqual(@as(usize, 2), saved.files.items.len);
    try testing.expectEqual(2 * half, saved.bytes);
    try testing.expectError(error.FileNotFound, tmp.dir.access(io, "a.png", .{}));
    try tmp.dir.access(io, "b.png", .{});
}
