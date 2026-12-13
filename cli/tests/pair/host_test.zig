// A host's judgement of one joining link, its clock the test's own (contracts/pair/pair-contract.md
// §4, §5): no hello within `timing.helloTimeoutMs` ends the link (a second hello: guests_test.zig), and
// a link the host has no memory to take is closed rather than lost. And its store's word on a guest's
// `blankColor` (§6a): a stored blank's new colour waits for the host to redraw it, a photo takes none.
// And the deadlines of a hand-over (§8): an open invite's time to live, a spent one's and an answer's.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const dispatch = @import("../../src/pair/run/dispatch.zig");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const inboxMod = @import("../../src/pair/link/inbox.zig");
const storeMod = @import("../../src/pair/host/store.zig");
const writes = @import("../../src/pair/host/writes.zig");
const rig = @import("rig.zig");
const testing = std.testing;

test "pair host: a link that sends no hello within timing.helloTimeoutMs is closed, pings or not" {
    var r: rig.HostRig = undefined;
    try r.start();
    defer r.stop();
    const h = r.h;
    const g = try r.guest(1, "s3cret", false);
    const deadline = (config.Timing{}).helloTimeoutMs;
    var buf: [16]u8 = undefined;
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), deadline);
    h.tick(deadline);
    try testing.expect(!g.ep.closed);
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .ping }), deadline + 1);
    h.tick(deadline + 1);
    try testing.expect(g.ep.closed and !g.welcomed);
}

test "pair host: a link the host has no memory to take is closed, not lost" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = threaded.io() };
    defer inbox.deinit();
    var failing = std.testing.FailingAllocator.init(testing.allocator, .{});
    const h = try hostMod.Host.create(failing.allocator(), threaded.io(), "Host");
    defer h.destroy();
    failing.fail_index = failing.alloc_index;
    try testing.expectError(error.OutOfMemory, h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "s", false, 0));
    failing.fail_index = std.math.maxInt(usize);
    try testing.expectEqual(@as(usize, 1), inbox.queue.items.len);
    try testing.expectEqual(inboxMod.Kind.closed, inbox.queue.items[0].kind);
    try testing.expectEqual(@as(u32, 2), inbox.queue.items[0].id);
}

test "pair host: a guest's new blank colour waits, once per project and newest, for the host to redraw it" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = storeMod.Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "b1", .name = "B", .blankColor = "#ffffff", .hasImage = true, .imageW = 65535, .imageH = 65535 }, null);
    var host = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":0,\"blankColor\":\"#00ff00\"}", .{});
    defer host.deinit();
    _ = try writes.update(&s, "b1", host.value.object, false);
    try testing.expectEqual(@as(usize, 0), s.recolours.items.len);
    for ([_][]const u8{ "{\"version\":1,\"blankColor\":\"#ff0000\"}", "{\"version\":2,\"blankColor\":\"#0000ff\"}" }) |body| {
        var p = try std.json.parseFromSlice(std.json.Value, a, body, .{});
        defer p.deinit();
        _ = try writes.update(&s, "b1", p.value.object, true);
    }
    try testing.expectError(error.noFile, s.getFile("b1", "original"));
    const r = s.takeRecolour().?;
    defer a.free(r.id);
    try testing.expectEqualStrings("#0000ff", &r.color);
    try testing.expect(s.takeRecolour() == null);
}

test "pair host: a guest's blank colour on a photo changes nothing, however often it is sent" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = storeMod.Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "ph", .name = "Photo", .hasImage = true, .imageW = 40, .imageH = 30 }, null);
    for ([_][]const u8{ "{\"version\":0,\"blankColor\":\"#ff0000\"}", "{\"version\":1,\"blankColor\":\"#0000ff\"}" }) |body| {
        var p = try std.json.parseFromSlice(std.json.Value, a, body, .{});
        defer p.deinit();
        const r = try writes.update(&s, "ph", p.value.object, true);
        try testing.expectEqualStrings("", r.blankColor);
        try testing.expect(!r.blank);
    }
    try testing.expectEqual(@as(usize, 0), s.recolours.items.len);
    // The host's own write still makes it one, and a project with no picture yet takes a guest's.
    var own = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":2,\"blankColor\":\"#00ff00\"}", .{});
    defer own.deinit();
    try testing.expectEqualStrings("#00ff00", (try writes.update(&s, "ph", own.value.object, false)).blankColor);
    _ = try s.share(.{ .id = "em", .name = "Empty" }, null);
    var first = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":0,\"blankColor\":\"#ff0000\"}", .{});
    defer first.deinit();
    try testing.expectEqualStrings("#ff0000", (try writes.update(&s, "em", first.value.object, true)).blankColor);
}

test "pair invite: an open invite lives timing.inviteTtlMs, a spent one and an answer until their open deadline" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const p = try pair.Pairing.create(a, threaded.io(), "Host", .{});
    defer p.destroy();
    p.lock(); // the pump's own clock stays out: every tick here is the test's
    defer p.unlock();
    const never = std.math.maxInt(i64);
    const ttl = (config.Timing{}).inviteTtlMs;
    try p.invites.ensureUnusedCapacity(a, 2);
    const open = try a.create(pair.pairing.Invite);
    open.* = .{ .hs = .{ .id = 5, .side = .offer, .gather_deadline = never, .open_deadline = 0 }, .created = 100 };
    p.invites.appendAssumeCapacity(open);
    const spent = try a.create(pair.pairing.Invite);
    spent.* = .{ .hs = .{ .id = 6, .side = .offer, .gather_deadline = never, .open_deadline = 500 }, .created = 100, .spent = true };
    p.invites.appendAssumeCapacity(spent);
    const answer = try a.create(pair.pairing.Answer);
    answer.* = .{ .hs = .{ .id = 7, .side = .answer, .gather_deadline = never, .open_deadline = 900 } };
    p.answer = answer;

    dispatch.tick(p, 500);
    try testing.expectEqual(@as(usize, 2), p.invites.items.len);
    dispatch.tick(p, 501); // the answered invite's link never opened
    try testing.expectEqual(@as(usize, 1), p.invites.items.len);
    try testing.expect(p.invites.items[0] == open);
    dispatch.tick(p, 900);
    try testing.expect(p.answer != null);
    dispatch.tick(p, 901);
    try testing.expect(p.answer == null);
    try p.invites.ensureUnusedCapacity(a, 1); // the answer's teardown took the invites with it
    const late = try a.create(pair.pairing.Invite);
    late.* = .{ .hs = .{ .id = 8, .side = .offer, .gather_deadline = never, .open_deadline = 0 }, .created = 100 };
    p.invites.appendAssumeCapacity(late);
    dispatch.tick(p, 100 + ttl);
    try testing.expectEqual(@as(usize, 1), p.invites.items.len);
    dispatch.tick(p, 100 + ttl + 1);
    try testing.expectEqual(@as(usize, 0), p.invites.items.len);
}
