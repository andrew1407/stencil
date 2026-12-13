//! A shared chat's pictures at the host's console (contracts/pair/pair-contract.md §6c): its own message
//! shows its staged uploads and its answer the files it wrote; a guest's pictures are that turn's
//! attachments and ride its entry, the host's uploads staying staged; and nothing is saved while shared.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const project = @import("../../src/project.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const plan = @import("../../src/console/llm/plan.zig");
const attach = @import("../../src/console/llm/attach.zig");
const pairChat = @import("../../src/console/handlers/pair/chat.zig");
const testing = std.testing;

fn hosting(session: anytype, io: std.Io) !*pair.Pairing {
    const p = try pair.Pairing.create(testing.allocator, io, "Studio", .{});
    session.pair.pairing = p;
    try p.startHosting();
    session.pair.chat_share = true;
    pairChat.share(session, p);
    return p;
}

/// How many pictures each kept entry names, in transcript order.
fn shown(p: *pair.Pairing, out: []usize) !usize {
    p.lock();
    defer p.unlock();
    const kept = p.host.?.chat.entries.items;
    for (kept, out[0..kept.len]) |k, *n| {
        var v = try std.json.parseFromSlice(std.json.Value, testing.allocator, k.json, .{});
        defer v.deinit();
        n.* = if (v.value.object.get("images")) |i| i.array.items.len else 0;
    }
    return kept.len;
}

test "pair chat: the host's message shows its staged uploads, and its answer the variants it wrote" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.attachedSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    _ = try hosting(&session, io);
    const p = session.pair.pairing.?;
    const written = "variant-stencil-pair-shown.png";
    defer std.Io.Dir.cwd().deleteFile(io, written) catch {};

    try testing.expect(!pairChat.turnBegin(&session, "two of mine"));
    const raw = "{\"reply\":\"One more.\",\"actions\":[],\"variants\":[{\"label\":\"stencil-pair-shown\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"}]}]}";
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, io, raw, "two of mine"));
    pairChat.turnEnd(&session);
    var n: [4]usize = undefined;
    try testing.expectEqual(@as(usize, 2), try shown(p, &n));
    try testing.expectEqualSlices(usize, &.{ 2, 1 }, n[0..2]);
    try testing.expectEqual(@as(usize, 0), session.pair.results.items.len);

    p.lock();
    const held = p.host.?.chat.pictures.held.items;
    const variant = try std.Io.Dir.cwd().readFileAlloc(io, written, a, .unlimited);
    defer a.free(variant);
    const same = std.mem.eql(u8, held[2].blob.bytes, variant);
    p.unlock();
    try testing.expect(same);
}

test "pair chat: a guest's pictures are its turn's attachments and ride its entry; the host's uploads stay staged" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.attachedSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const p = try hosting(&session, threaded.io());
    const png = try fixture.pngOf(a, 2, 2);
    defer a.free(png);
    session.pair.turn_guest = true;
    session.pair.turn_pictures = &.{ .{ .type = .png, .bytes = png }, .{ .type = .webp, .bytes = "RIFF\x00\x00\x00\x00WEBPVP8 " } };

    var sent: std.ArrayList([]u8) = .empty;
    defer {
        for (sent.items) |x| a.free(x);
        sent.deinit(a);
    }
    try attach.uploadsB64(&session, &sent);
    try testing.expectEqual(@as(usize, 1), sent.items.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "the guest's picture 2 could not be shown to the assistant") != null);

    try testing.expect(!pairChat.turnBegin(&session, ""));
    pairChat.turnEnd(&session);
    var n: [4]usize = undefined;
    try testing.expectEqual(@as(usize, 2), try shown(p, &n));
    try testing.expectEqual(@as(usize, 2), n[0]);
    try testing.expectEqual(@as(usize, 0), session.pair.turn_pictures.len);
    try testing.expectEqual(@as(usize, 2), session.liveAttachments().len);
}

test "pair chat: while the host shares its chat, a saved project carries none of it" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var buf: [std.fs.max_path_bytes]u8 = undefined;
    const root = buf[0..try tmp.dir.realPath(io, &buf)];
    const path = try std.fmt.allocPrint(a, "{s}/shared.stencil", .{root});
    defer a.free(path);
    session.chat_on = true;
    try session.appendChatTurn(.user, "a guest's words");
    try session.appendChatTurn(.assistant, "an answer");

    session.pair.chat_share = true;
    try testing.expect(!session.chatStored());
    try project.saveInto(&session, io, path, .{ .name = "shared" });
    const shared = try tmp.dir.readFileAlloc(io, "shared.stencil", a, .unlimited);
    defer a.free(shared);
    try testing.expect(std.mem.indexOf(u8, shared, "a guest's words") == null);

    session.pair.chat_share = false;
    try project.saveInto(&session, io, path, .{ .name = "shared" });
    const own = try tmp.dir.readFileAlloc(io, "shared.stencil", a, .unlimited);
    defer a.free(own);
    try testing.expect(std.mem.indexOf(u8, own, "a guest's words") != null);
}
