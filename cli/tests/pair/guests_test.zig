// The host's two judgements over its guest links (src/pair/host/guests.zig): a hello is judged once,
// its secret wiped whatever the verdict; and past the shared pool's cap only an open, joined link
// that holds more than the crossing one is closed.
const std = @import("std");
const frame = @import("../../src/pair/wire/frame.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const guests = @import("../../src/pair/host/guests.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const testing = std.testing;

const a = testing.allocator;
const hello = "{\"v\":1,\"name\":\"G\",\"clientId\":\"c\",\"secret\":\"s3cret\"}";

fn say(g: *hostMod.Guest, json: []const u8) void {
    var buf: [256]u8 = undefined;
    g.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = json }), 1);
}

test "pair guests: a hello is judged once, and the invite's secret is gone after it, welcome or not" {
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    const h = try hostMod.Host.create(a, threaded.io(), "Host");
    defer h.destroy();

    const g = (try h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "s3cret", false, 0)).?;
    say(g, hello);
    try testing.expect(g.welcomed and !g.ep.closed);
    try testing.expectEqual(@as(usize, 0), g.secret_len);
    say(g, hello);
    try testing.expect(g.ep.closed and g.ep.close_code == .badStream);

    const wrong = (try h.addLink(.{ .id = 3, .body = .{ .loopback = 4 }, .inbox = &inbox }, "other", false, 0)).?;
    say(wrong, hello);
    try testing.expect(wrong.ep.closed and wrong.ep.close_code == .badSecret);
    try testing.expectEqual(@as(usize, 0), wrong.secret_len);
}

test "pair guests: eviction passes over the host's own link and a closed one, and spares a crossing link that holds most" {
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var inbox = inboxMod.Inbox{ .gpa = a, .io = threaded.io() };
    defer inbox.deinit();
    const h = try hostMod.Host.create(a, threaded.io(), "Host");
    defer h.destroy();

    const own = (try h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "", true, 0)).?;
    var g: [3]*hostMod.Guest = undefined;
    for (&g, 0..) |*slot, i| {
        const id: u32 = @intCast(2 * i + 3);
        slot.* = (try h.addLink(.{ .id = id, .body = .{ .loopback = id + 1 }, .inbox = &inbox }, "s3cret", false, 0)).?;
        say(slot.*, hello);
    }
    own.ep.rx.held = 9000;
    g[0].ep.rx.held = 700;
    g[1].ep.close(.idle);
    g[1].ep.rx.held = 900;
    g[2].ep.rx.held = 100;
    try testing.expect(guests.evict(h, &g[2].ep.rx));
    try testing.expect(g[0].ep.closed and g[0].ep.close_code == .bodyTooLarge);
    try testing.expect(!own.ep.closed and !g[2].ep.closed);

    own.ep.rx.held = 0;
    g[0].ep.rx.held = 0;
    g[1].ep.rx.held = 0;
    try testing.expect(!guests.evict(h, &g[2].ep.rx));
    try testing.expect(!g[2].ep.closed);
    g[2].ep.rx.held = 0; // the pool counted none of these bytes
}
