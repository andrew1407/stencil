//! A loopback Anthropic Messages endpoint for the direct-wire suites: it answers every POST
//! with one canned status and body until stopped, and records what the last request carried —
//! its request line, headers and body — so a test sees exactly what left the CLI. Plain http
//! on 127.0.0.1: the one place the transport lets a key travel without TLS.
const std = @import("std");
const loopback = @import("../net/loopback.zig");
const testing = std.testing;

pub const Mock = struct {
    srv: loopback.Serving(Mock) = undefined,
    port: u16 = 0,
    status: []const u8,
    reply: []const u8,
    hits: usize = 0,
    head: std.ArrayList(u8) = .empty, // the request line and headers, as sent
    body: std.ArrayList(u8) = .empty,

    pub fn start(status: []const u8, reply: []const u8) !*Mock {
        const self = try testing.allocator.create(Mock);
        errdefer testing.allocator.destroy(self);
        self.* = .{ .status = status, .reply = reply };
        try self.srv.start(self, onConnection, 40211, 40271, false);
        self.port = self.srv.port;
        return self;
    }

    /// Stop serving; what was recorded stays readable until `deinit`.
    pub fn stop(self: *Mock) void {
        self.srv.stop();
    }

    pub fn deinit(self: *Mock) void {
        const a = testing.allocator;
        self.head.deinit(a);
        self.body.deinit(a);
        a.destroy(self);
    }

    /// `http://127.0.0.1:<port>`, caller-owned.
    pub fn base(self: *const Mock, a: std.mem.Allocator) ![]u8 {
        return a.print("http://127.0.0.1:{d}", .{self.port});
    }

    /// The value of header `name` in the recorded request (case-insensitive), or null.
    pub fn header(self: *const Mock, name: []const u8) ?[]const u8 {
        var it = std.mem.splitSequence(u8, self.head.items, "\r\n");
        while (it.next()) |line| {
            const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
            if (std.ascii.eqlIgnoreCase(line[0..colon], name)) return std.mem.trim(u8, line[colon + 1 ..], " ");
        }
        return null;
    }

    fn onConnection(self: *Mock, io: std.Io, stream: std.Io.net.Stream, _: *const std.atomic.Value(bool)) void {
        self.answer(io, stream) catch {};
    }

    fn answer(self: *Mock, io: std.Io, stream: std.Io.net.Stream) !void {
        const a = testing.allocator;
        var rbuf: [8192]u8 = undefined;
        var reader = stream.reader(io, &rbuf);
        self.head.clearRetainingCapacity();
        self.body.clearRetainingCapacity();
        var length: usize = 0;
        while (true) {
            const line = try reader.interface.takeDelimiterInclusive('\n');
            if (line.len <= 2) break; // the blank line ending the head
            try self.head.appendSlice(a, line);
            const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
            if (std.ascii.eqlIgnoreCase(line[0..colon], "content-length"))
                length = try std.fmt.parseInt(usize, std.mem.trim(u8, line[colon + 1 ..], " \r\n"), 10);
        }
        try self.body.resize(a, length);
        try reader.interface.readSliceAll(self.body.items);
        self.hits += 1;
        var wbuf: [4096]u8 = undefined;
        var writer = stream.writer(io, &wbuf);
        try writer.interface.print("HTTP/1.1 {s}\r\nContent-Type: application/json\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n", .{ self.status, self.reply.len });
        try writer.interface.writeAll(self.reply);
        try writer.interface.flush();
    }
};
