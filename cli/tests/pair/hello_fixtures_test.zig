// Walks common/fixtures/pair/hello.json (contracts/pair/pair-contract.md §5) against the cli's host:
// each hello, from a raw peer behind its invite's secret and `guests` already welcomed, is welcomed
// under the name the host keeps or closed with its code, checked in the contract's order; and against
// its guest: each welcome is kept as its name, link id and access, or closes the link.
const std = @import("std");
const frame = @import("../../src/pair/wire/frame.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const tunnelMod = @import("../../src/pair/guest/tunnel.zig");
const config = @import("../../src/pair/config.zig");
const fx = @import("../fixture_corpus.zig");
const testing = std.testing;

const other = "{\"v\":1,\"name\":\"Other\",\"clientId\":\"c0\",\"secret\":\"s\"}";

fn say(g: *hostMod.Guest, json: []const u8, buf: []u8) void {
    g.ep.receive(frame.encodeInto(buf, .{ .type = .hello, .payload = json }), 1);
}

test "pair hello corpus: each hello is welcomed under its kept name or closed with its code" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/hello.json");
    const buf = try a.alloc(u8, 64 * 1024);
    for (fx.member(doc, "cases").?.array.items) |c| {
        const name = fx.memberStr(c, "name").?;
        var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = w.io() };
        defer inbox.deinit();
        const h = try hostMod.Host.create(testing.allocator, w.io(), "Host");
        defer h.destroy();
        var id: u32 = 1;
        for (0..@intCast(fx.member(c, "guests").?.integer)) |_| {
            const g = (try h.addLink(.{ .id = id, .body = .{ .loopback = id + 1 }, .inbox = &inbox }, "s", false, 0)).?;
            id += 2;
            say(g, other, buf);
        }
        const g = (try h.addLink(.{ .id = id, .body = .{ .loopback = id + 1 }, .inbox = &inbox }, fx.memberStr(c, "secret").?, false, 0)) orelse {
            w.fail("hello {s}: the link was refused before its hello\n", .{name});
            continue;
        };
        say(g, try fx.stringify(a, fx.member(c, "hello").?), buf);
        w.walked += 1;
        const want = fx.member(c, "expect").?;
        if (fx.memberStr(want, "close")) |code| {
            if (!g.ep.closed or !std.mem.eql(u8, @tagName(g.ep.close_code), code)) w.fail("hello {s}: {s}, want {s}\n", .{ name, if (g.ep.closed) @tagName(g.ep.close_code) else "welcomed", code });
        } else if (!g.welcomed or !std.mem.eql(u8, g.name(), fx.memberStr(want, "name").?)) {
            w.fail("hello {s}: not welcomed as its name\n", .{name});
        }
    }
    try w.report("pair hello");
}

test "pair hello corpus: each welcome is kept as its name, link id and access, or closes the link" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/hello.json");
    const buf = try a.alloc(u8, 64 * 1024);
    for (fx.member(doc, "welcomes").?.array.items) |c| {
        const name = fx.memberStr(c, "name").?;
        var inbox = inboxMod.Inbox{ .gpa = testing.allocator, .io = w.io() };
        defer inbox.deinit();
        const t = try tunnelMod.Tunnel.create(testing.allocator, .{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &inbox }, "{}", 0);
        defer t.destroy();
        const json = try fx.stringify(a, fx.member(c, "welcome").?);
        const times: usize = if (fx.member(c, "twice")) |v| (if (v.bool) 2 else 1) else 1;
        for (0..times) |_| t.ep.receive(frame.encodeInto(buf, .{ .type = .welcome, .payload = json }), 1);
        w.walked += 1;
        const want = fx.member(c, "expect").?;
        if (fx.memberStr(want, "close")) |code| {
            if (!t.ep.closed or !std.mem.eql(u8, @tagName(t.ep.close_code), code)) w.fail("welcomes {s}: {s}, want {s}\n", .{ name, if (t.ep.closed) @tagName(t.ep.close_code) else "welcomed", code });
            continue;
        }
        const addr = t.address();
        const link = if (addr.len > config.address_suffix.len + 8) addr["https://".len .. addr.len - config.address_suffix.len] else "";
        const same = t.welcomed and !t.ep.closed and std.mem.eql(u8, t.peerName(), fx.memberStr(want, "name").?) and
            std.mem.eql(u8, link, fx.memberStr(want, "linkId").?) and std.mem.eql(u8, @tagName(t.access), fx.memberStr(want, "access").?);
        if (!same) w.fail("welcomes {s}: kept '{s}' '{s}' {s}\n", .{ name, t.peerName(), link, @tagName(t.access) });
    }
    try w.report("pair welcomes");
}
