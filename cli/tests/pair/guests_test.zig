// The host's two judgements over its guest links (src/pair/host/guests.zig): a hello is judged once,
// its secret wiped whatever the verdict; and past the shared pool's cap only an open, joined link
// that holds more than the crossing one is closed.
const std = @import("std");
const hostMod = @import("../../src/pair/host/host.zig");
const guests = @import("../../src/pair/host/guests.zig");
const rig = @import("rig.zig");
const testing = std.testing;

const hello = rig.helloJson("G", "c", "s3cret");
const say = rig.sayHello;

test "pair guests: a hello is judged once, and the invite's secret is gone after it, welcome or not" {
    var r: rig.HostRig = undefined;
    try r.start();
    defer r.stop();

    const g = try r.guest(1, "s3cret", false);
    say(g, hello);
    try testing.expect(g.welcomed and !g.ep.closed);
    try testing.expectEqual(@as(usize, 0), g.secret_len);
    say(g, hello);
    try testing.expect(g.ep.closed and g.ep.close_code == .badStream);

    const wrong = try r.guest(3, "other", false);
    say(wrong, hello);
    try testing.expect(wrong.ep.closed and wrong.ep.close_code == .badSecret);
    try testing.expectEqual(@as(usize, 0), wrong.secret_len);
}

test "pair guests: eviction passes over the host's own link and a closed one, and spares a crossing link that holds most" {
    var r: rig.HostRig = undefined;
    try r.start();
    defer r.stop();
    const h = r.h;

    const own = try r.guest(1, "", true);
    var g: [3]*hostMod.Guest = undefined;
    for (&g, 0..) |*slot, i| {
        const id: u32 = @intCast(2 * i + 3);
        slot.* = try r.guest(id, "s3cret", false);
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
