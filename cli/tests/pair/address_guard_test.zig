// The pair address outside its pairing (contracts/pair/pair-contract.md §7): the fetch guard and
// the server dial refuse it before any lookup, a server call with no pairing behind it fails
// without the network, and a hosted project never reaches a launch link or the assistant.
const std = @import("std");
const net = @import("../../src/net.zig");
const server = @import("../../src/server/client.zig");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const browser = @import("../../src/console/handlers/apps/browser.zig");
const llmConfig = @import("../../src/console/llm/config.zig");
const Capture = @import("../console/console_harness.zig").Capture;
const testing = std.testing;

test "pair address: the guards refuse it unresolved, and no pairing means no network" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try testing.expectError(net.Error.BlockedHost, net.fetch(a, io, "https://abcd1234.pair.invalid/a.png", false));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "reached only through its pairing") != null);
    try testing.expectError(net.Error.BlockedHost, net.dialServer(io, "ABCD1234.pair.invalid", 8091));
    try testing.expectError(server.Error.HttpFailed, server.rawRequest(a, io, "https://abcd1234.pair.invalid/projects", .GET, null, &.{}));
    // A login before the host changes neither answer (addresses.json): still a pair address, still refused.
    try testing.expectError(net.Error.BlockedHost, net.fetch(a, io, "https://user@abcd1234.pair.invalid/a.png", false));
    try testing.expectError(server.Error.HttpFailed, server.rawRequest(a, io, "https://user:pw@abcd1234.pair.invalid/projects", .GET, null, &.{}));
}

test "pair address: a hosted project goes inline into a launch link and stays out of the assistant's servers" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    _ = try console.handle(&session, io, "/blank 8 6 white");
    _ = try console.handle(&session, io, "/pair host");
    try testing.expect(session.hasRemote());
    const json = try browser.payloadJson(&session, false);
    defer a.free(json);
    try testing.expect(std.mem.indexOf(u8, json, ".pair.invalid") == null);
    var arena = std.heap.ArenaAllocator.init(a);
    defer arena.deinit();
    const ctx = try llmConfig.consoleContext(&session, arena.allocator(), true);
    try testing.expect(std.mem.indexOf(u8, ctx, ".pair.invalid") == null);
}
