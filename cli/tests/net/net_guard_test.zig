// The guard every outbound request inherits, driven against a real loopback server through
// serverClient.rawRequest — the server-connect path, which judges its host as a server target
// (net.RequestOptions.server_target) and must still cap the body and refuse a redirect.
const std = @import("std");
const net = @import("../../src/net.zig");
const job = @import("../../src/net/job.zig");
const server = @import("../../src/server/client.zig");
const loopback = @import("loopback.zig");
const testing = std.testing;

test "a response over the fetch cap is refused, not buffered" {
    var fake = try Fake.start("HTTP/1.1 200 OK\r\nContent-Length: 134217728\r\n\r\n", .flood);
    defer fake.stop();
    const url = try fake.url(testing.allocator);
    defer testing.allocator.free(url);

    try testing.expectError(error.HttpFailed, server.rawRequest(testing.allocator, fake.io, url, .GET, null, &.{}));
    try testing.expectEqual(@as(u32, 1), fake.hits.load(.acquire));
}

test "a redirect is refused, and the target is never fetched" {
    // The classic pivot: a server the user named 302s to the cloud-metadata address.
    var fake = try Fake.start("HTTP/1.1 302 Found\r\nLocation: http://169.254.169.254/latest/meta-data/\r\nContent-Length: 0\r\n\r\n", .plain);
    defer fake.stop();
    const url = try fake.url(testing.allocator);
    defer testing.allocator.free(url);

    try testing.expectError(error.HttpFailed, server.rawRequest(testing.allocator, fake.io, url, .GET, null, &.{}));
    try testing.expectEqual(@as(u32, 1), fake.hits.load(.acquire)); // one hop only
    try testing.expect(server.lastReject() == null); // never reached a status we could record
}

test "the host guard still applies to everything except the server-connect path" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const opts = net.RequestOptions{};
    try testing.expectError(error.BlockedHost, net.request(testing.allocator, io, "http://169.254.169.254/latest/meta-data/", opts));
}

test "--strict-fetch makes a loose fetch refuse loopback for the whole run" {
    var fake = try Fake.start("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok", .plain);
    defer fake.stop();
    const url = try fake.url(testing.allocator);
    defer testing.allocator.free(url);

    const body = try net.fetch(testing.allocator, fake.io, url, false); // a user-named loopback URL
    testing.allocator.free(body);
    net.setStrictFetch(true);
    defer net.setStrictFetch(false);
    try testing.expectError(error.BlockedHost, net.fetch(testing.allocator, fake.io, url, false));
    try testing.expectEqual(@as(u32, 1), fake.hits.load(.acquire)); // the refused one never connected
}

test "a host that never answers is dropped at the deadline, not waited on" {
    var fake = try Fake.start("", .stall);
    defer fake.stop();
    const url = try fake.url(testing.allocator);
    defer testing.allocator.free(url);

    // A named server (loopback is a server target) that accepts and then says nothing.
    const opts = net.RequestOptions{ .server_target = true, .timeout_ms = 300 };
    const started = std.Io.Clock.now(.awake, fake.io).toMilliseconds();
    try testing.expectError(error.TimedOut, net.request(testing.allocator, fake.io, url, opts));
    const waited = std.Io.Clock.now(.awake, fake.io).toMilliseconds() - started;
    try testing.expect(waited >= 300); // it really waited its budget …
    try testing.expect(waited < net.DEFAULT_TIMEOUT_MS / 2); // … its own, not the 30 s default (the server never answers)
    try testing.expectEqual(@as(u32, 1), fake.hits.load(.acquire));
}

const Presses = struct {
    left: usize,
    fn poll(ctx: *anyopaque, _: i32) bool {
        const self: *Presses = @ptrCast(@alignCast(ctx));
        if (self.left == 0) return true;
        self.left -= 1;
        return false;
    }
};

fn expectCancelledSoon(fake: *Fake, waiter: ?net.Waiter) !void {
    const url = try fake.url(testing.allocator);
    defer testing.allocator.free(url);
    const headers = [_]std.http.Header{.{ .name = "authorization", .value = "Bearer t" }};
    const opts = net.RequestOptions{ .server_target = true, .payload = "{}", .extra_headers = &headers, .timeout_ms = 120_000 };
    const t0 = std.Io.Clock.now(.awake, fake.io).toMilliseconds();
    try testing.expectError(error.Cancelled, net.requestWatched(testing.allocator, fake.io, url, opts, waiter));
    try testing.expect(std.Io.Clock.now(.awake, fake.io).toMilliseconds() - t0 < 60_000); // the press, not the 120 s deadline
}

test "a request under a watch gives up at a Ctrl-C, not at its deadline" {
    var fake = try Fake.start("", .stall);
    defer fake.stop();
    var presses = Presses{ .left = 2 };
    try expectCancelledSoon(fake, .{ .ctx = &presses, .poll = Presses.poll });
}

test "a request that brings no watch runs under the one installed for its thread" {
    var fake = try Fake.start("", .stall);
    defer fake.stop();
    var presses = Presses{ .left = 2 };
    const prev = job.watchThread(.{ .ctx = &presses, .poll = Presses.poll });
    defer _ = job.watchThread(prev);
    try expectCancelledSoon(fake, null);
}

/// A one-request HTTP server on loopback. `.plain` answers with `head`; `.flood` then pours
/// bytes to run past the 64 MiB cap; `.stall` accepts the request and never answers at all.
const Fake = struct {
    const Mode = enum { plain, flood, stall };

    srv: loopback.Serving(Fake) = undefined,
    io: std.Io = undefined, // the server's own, which the tests' clients share
    port: u16 = 0,
    head: []const u8,
    mode: Mode,
    hits: std.atomic.Value(u32) = .init(0),

    fn start(head: []const u8, mode: Mode) !*Fake {
        const self = try testing.allocator.create(Fake);
        errdefer testing.allocator.destroy(self);
        self.* = .{ .head = head, .mode = mode };
        try self.srv.start(self, answer, 39871, 39931, true);
        self.io = self.srv.io();
        self.port = self.srv.port;
        return self;
    }

    fn stop(self: *Fake) void {
        self.srv.stop(); // also ends a stalling answer
        testing.allocator.destroy(self);
    }

    fn url(self: *Fake, a: std.mem.Allocator) ![]u8 {
        return a.print("http://127.0.0.1:{d}/x", .{self.port});
    }

    fn answer(self: *Fake, io: std.Io, stream: std.Io.net.Stream, stopping: *const std.atomic.Value(bool)) void {
        _ = self.hits.fetchAdd(1, .release);

        var rbuf: [4096]u8 = undefined;
        var reader = stream.reader(io, &rbuf);
        while (reader.interface.takeDelimiterInclusive('\n')) |line| {
            if (line.len <= 2) break; // the blank line ending the request head
        } else |_| {}

        if (self.mode == .stall) {
            while (!stopping.load(.acquire)) io.sleep(.fromMilliseconds(5), .awake) catch break;
            return;
        }
        var wbuf: [64 * 1024]u8 = undefined;
        var writer = stream.writer(io, &wbuf);
        writer.interface.writeAll(self.head) catch return;
        if (self.mode == .flood) {
            const chunk: [4096]u8 = @splat('x');
            while (true) writer.interface.writeAll(&chunk) catch break;
        }
        writer.interface.flush() catch {};
    }
};
