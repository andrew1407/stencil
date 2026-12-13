//! The console suites' shared rig: the PNG fixture, the working image, a capture of what the
//! user is told through `logo.print`, a clock a test moves and a hidden read that answers.
const std = @import("std");
const console = @import("../../src/console.zig");
const image = @import("../../src/media/image.zig");

pub const sample = @embedFile("sample.png");

pub fn cur(session: *console.Session) image.Rgba8 {
    return session.current().*;
}

/// What the user is told through `logo.print`, captured by the console's own test fixture.
pub const Capture = @import("../../src/console/llm/fixture.zig").Capture;

var clock_vt: std.Io.VTable = undefined;
/// The time `fakeClock`'s Io tells: a session TTL runs on the Io's clock, and a test moves this.
pub var clock_ms: i64 = 1_700_000_000_000;
fn clockNow(_: ?*anyopaque, _: std.Io.Clock) std.Io.Timestamp {
    return .{ .nanoseconds = @as(i96, clock_ms) * std.time.ns_per_ms };
}
pub fn fakeClock(base: std.Io) std.Io {
    clock_vt = base.vtable.*;
    clock_vt.now = clockNow;
    return .{ .userdata = base.userdata, .vtable = &clock_vt };
}

/// The hidden read the console installs, answering with `answer` and recording the question.
pub const Reader = struct {
    answer: []const u8,
    asked: usize = 0,
    question_buf: [64]u8 = undefined,
    q_len: usize = 0,
    pub fn read(ctx: ?*anyopaque, question_text: []const u8, out: []u8) ?usize {
        const self: *Reader = @ptrCast(@alignCast(ctx.?));
        self.asked += 1;
        self.q_len = @min(question_text.len, self.question_buf.len);
        @memcpy(self.question_buf[0..self.q_len], question_text[0..self.q_len]);
        @memcpy(out[0..self.answer.len], self.answer);
        return self.answer.len;
    }
    pub fn question(self: *const Reader) []const u8 {
        return self.question_buf[0..self.q_len];
    }
};

/// A folder of the test's own under the working directory — the console reads and writes paths
/// relative to it — removed with everything in it when the test ends, so no two runs share a file
/// and a failed one leaves nothing beside the sources.
pub const Scratch = struct {
    arena: std.heap.ArenaAllocator,
    io: std.Io,
    root: []const u8,

    pub fn init(io: std.Io) !Scratch {
        var arena = std.heap.ArenaAllocator.init(std.testing.allocator);
        errdefer arena.deinit();
        var rnd: [8]u8 = undefined;
        io.random(&rnd);
        const root = try std.fmt.allocPrint(arena.allocator(), ".zig-cache/tmp/console-{s}", .{&std.fmt.bytesToHex(rnd, .lower)});
        try std.Io.Dir.cwd().createDirPath(io, root);
        return .{ .arena = arena, .io = io, .root = root };
    }

    pub fn deinit(self: *Scratch) void {
        std.Io.Dir.cwd().deleteTree(self.io, self.root) catch {};
        self.arena.deinit();
    }

    /// `name` inside the folder, as the path a command line or a script names.
    pub fn at(self: *Scratch, name: []const u8) ![]const u8 {
        return std.fmt.allocPrint(self.arena.allocator(), "{s}/{s}", .{ self.root, name });
    }

    /// A command line or a script body built around those paths; it lives as long as the folder.
    pub fn line(self: *Scratch, comptime fmt: []const u8, args: anytype) ![]const u8 {
        return std.fmt.allocPrint(self.arena.allocator(), fmt, args);
    }

    /// Writes `name` in the folder and returns its path.
    pub fn write(self: *Scratch, name: []const u8, data: []const u8) ![]const u8 {
        const path = try self.at(name);
        try std.Io.Dir.cwd().writeFile(self.io, .{ .sub_path = path, .data = data });
        return path;
    }

    /// The bytes of `name` in the folder, the caller's to free.
    pub fn read(self: *Scratch, gpa: std.mem.Allocator, name: []const u8) ![]u8 {
        return std.Io.Dir.cwd().readFileAlloc(self.io, try self.at(name), gpa, .limited(1 << 20));
    }
};

/// A console session over its own scratch folder, what it tells the user captured. `init` with a
/// file name writes the 16x12 sample under it and uploads it; with null nothing is loaded yet.
pub const Loaded = struct {
    threaded: std.Io.Threaded,
    session: console.Session,
    cap: Capture,
    scratch: Scratch,

    pub fn init(self: *Loaded, upload: ?[]const u8) !void {
        const a = std.testing.allocator;
        self.threaded = std.Io.Threaded.init(a, .{});
        errdefer self.threaded.deinit();
        self.scratch = try Scratch.init(self.threaded.io());
        errdefer self.scratch.deinit();
        self.session = .{ .gpa = a };
        self.cap = Capture.init(a);
        self.cap.install();
        errdefer self.close();
        if (upload) |name| _ = try self.run("/upload {s}", .{try self.scratch.write(name, sample)});
    }

    pub fn io(self: *Loaded) std.Io {
        return self.threaded.io();
    }

    /// One command line through `console.handle`, formatted first.
    pub fn run(self: *Loaded, comptime fmt: []const u8, args: anytype) !bool {
        return console.handle(&self.session, self.io(), try self.scratch.line(fmt, args));
    }

    fn close(self: *Loaded) void {
        @import("../../src/app/logo.zig").clearSink();
        self.cap.deinit();
        self.session.deinit();
    }

    pub fn deinit(self: *Loaded) void {
        self.close();
        self.scratch.deinit();
        self.threaded.deinit();
    }
};
