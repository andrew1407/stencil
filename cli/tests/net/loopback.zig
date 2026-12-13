//! The loopback listener the tests' fake servers stand on: the first free port of a range on
//! 127.0.0.1, the one dial that wakes an accept blocked on it so its serve thread can end, and
//! the serve thread itself (`Serving`).
const std = @import("std");

pub const Listening = struct {
    server: std.Io.net.Server,
    port: u16,
};

/// Listens on 127.0.0.1 at the first port in `from..to` no one holds, else `error.NoFreePort`.
pub fn listen(io: std.Io, from: u16, to: u16) !Listening {
    var port = from;
    while (port < to) : (port += 1) {
        var addr = std.Io.net.IpAddress.parse("127.0.0.1", port) catch unreachable;
        const server = addr.listen(io, .{ .reuse_address = true }) catch continue;
        return .{ .server = server, .port = port };
    }
    return error.NoFreePort;
}

/// One loopback dial wakes the accept on every OS: Windows refuses shutdown on a listener.
pub fn wake(io: std.Io, port: u16) void {
    const addr = std.Io.net.IpAddress.parse("127.0.0.1", port) catch unreachable;
    if (addr.connect(io, .{ .mode = .stream })) |s| s.close(io) else |_| {}
}

/// A fake server's accept loop on a thread of its own, over its own `std.Io.Threaded`: `answer`
/// runs for each connection (only the first with `once`) until `stop`, and gets the stop flag so
/// an answer that stalls on purpose can end with the server. The connection closes after it.
pub fn Serving(comptime Ctx: type) type {
    return struct {
        const Self = @This();
        pub const Answer = *const fn (ctx: *Ctx, io: std.Io, stream: std.Io.net.Stream, stopping: *const std.atomic.Value(bool)) void;

        threaded: std.Io.Threaded,
        listener: std.Io.net.Server,
        port: u16,
        thread: std.Thread,
        stopping: std.atomic.Value(bool),
        ctx: *Ctx,
        answer: Answer,
        once: bool,

        /// Listens on the first free port of `from..to` and starts serving; `self` stays put until `stop`.
        pub fn start(self: *Self, ctx: *Ctx, answer: Answer, from: u16, to: u16, once: bool) !void {
            self.threaded = std.Io.Threaded.init(std.testing.allocator, .{});
            errdefer self.threaded.deinit();
            self.stopping = .init(false);
            self.ctx = ctx;
            self.answer = answer;
            self.once = once;
            const l = try listen(self.io(), from, to);
            self.listener = l.server;
            self.port = l.port;
            errdefer self.listener.deinit(self.io());
            self.thread = try std.Thread.spawn(.{}, loop, .{self});
        }

        pub fn io(self: *Self) std.Io {
            return self.threaded.io();
        }

        /// Ends the loop (waking an accept it is blocked in), joins it, closes the listener and the io.
        pub fn stop(self: *Self) void {
            self.stopping.store(true, .release);
            wake(self.io(), self.port);
            self.thread.join();
            self.listener.deinit(self.io());
            self.threaded.deinit();
        }

        fn loop(self: *Self) void {
            const sio = self.io();
            while (true) {
                const stream = self.listener.accept(sio) catch return;
                defer stream.close(sio);
                if (self.stopping.load(.acquire)) return;
                self.answer(self.ctx, sio, stream, &self.stopping);
                if (self.once) return;
            }
        }
    };
}
