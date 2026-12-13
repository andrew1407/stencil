//! A loopback HTTP server for the script suites: it answers every GET for the files it was
//! given until stopped, so a `--script` run, a planner and an executor can each fetch the same
//! URL. Loopback passes the guard only for a URL the user named, which is what a script is.
const std = @import("std");
const loopback = @import("../net/loopback.zig");
const testing = std.testing;

pub const File = struct { path: []const u8, body: []const u8 };

pub const Served = struct {
    srv: loopback.Serving(Served) = undefined,
    port: u16 = 0,
    files: []const File,

    pub fn start(files: []const File) !*Served {
        const self = try testing.allocator.create(Served);
        errdefer testing.allocator.destroy(self);
        self.* = .{ .files = files };
        try self.srv.start(self, answer, 39941, 40001, false);
        self.port = self.srv.port;
        return self;
    }

    pub fn stop(self: *Served) void {
        self.srv.stop();
        testing.allocator.destroy(self);
    }

    /// `http://127.0.0.1:<port>/<path>`, caller-owned.
    pub fn url(self: *const Served, a: std.mem.Allocator, path: []const u8) ![]u8 {
        return a.print("http://127.0.0.1:{d}/{s}", .{ self.port, path });
    }

    fn answer(self: *Served, io: std.Io, stream: std.Io.net.Stream, _: *const std.atomic.Value(bool)) void {
        var rbuf: [4096]u8 = undefined;
        var reader = stream.reader(io, &rbuf);
        const first = reader.interface.takeDelimiterInclusive('\n') catch return;
        var words = std.mem.tokenizeScalar(u8, first, ' ');
        _ = words.next(); // the method
        const target = std.mem.trimStart(u8, words.next() orelse "", "/");
        var pbuf: [256]u8 = undefined; // the reads below reuse `rbuf`, which `target` points into
        const n = @min(target.len, pbuf.len);
        @memcpy(pbuf[0..n], target[0..n]);
        const path = pbuf[0..n];
        while (reader.interface.takeDelimiterInclusive('\n')) |line| {
            if (line.len <= 2) break; // the blank line ending the request head
        } else |_| {}

        var body: ?[]const u8 = null;
        for (self.files) |f| if (std.mem.eql(u8, f.path, path)) {
            body = f.body;
        };
        var wbuf: [64 * 1024]u8 = undefined;
        var writer = stream.writer(io, &wbuf);
        const status = if (body != null) "200 OK" else "404 Not Found";
        const b = body orelse "";
        writer.interface.print("HTTP/1.1 {s}\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n", .{ status, b.len }) catch return;
        writer.interface.writeAll(b) catch return;
        writer.interface.flush() catch {};
    }
};
