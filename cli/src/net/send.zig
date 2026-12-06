//! The wire under net.zig's guard: one exchange, the 64 MiB body cap and the per-request
//! deadline. std.http.Client takes no timeout, so a deadlined request runs as a concurrent
//! task and is CANCELLED once its budget is gone — Io interrupts the blocked syscall, so a
//! silent host costs one deadline instead of a worker wedged forever.
const std = @import("std");
const report = @import("../report/report.zig");
const fetchPool = @import("fetchPool.zig");
const pin = @import("pin.zig");
const shown = @import("shown.zig");
const constants = @import("../json/constants.zig");

pub const Error = error{ HttpFailed, BlockedHost, TimedOut };

/// Hard cap on the bytes read from a single fetch (constants.json NETWORK.fetchBodyMaxBytes): bounds
/// memory against a host streaming an endless body, which matters for scrape's many untrusted URLs.
pub const MAX_FETCH_BYTES = constants.int("NETWORK", "fetchBodyMaxBytes");

/// ms one exchange may take end to end — connect, TLS, request, body. Generous for a big
/// image over a slow link, short enough that a stalling host never owns the prompt thread.
pub const DEFAULT_TIMEOUT_MS: u32 = 30_000;

pub const RequestOptions = struct {
    /// null lets std.http.Client infer it (GET without a payload, POST with one).
    method: ?std.http.Method = null,
    payload: ?[]const u8 = null,
    extra_headers: []const std.http.Header = &.{},
    /// Block loopback in addition to the always-blocked internal ranges — pass true for
    /// sub-resource URLs harvested from untrusted scanned content, false for user-named URLs.
    strict: bool = false,
    /// A collaboration server the user named: its host is judged by blockedRanges.json's
    /// `serverTarget` policy (private admitted) and the exchange dials the address judged.
    server_target: bool = false,
    /// ms, 0 = wait forever. The LLM path passes its own, longer budget
    /// (llm.request_timeout_ms = providers.json timeouts.perSurface.cli.chatSeconds).
    timeout_ms: u32 = DEFAULT_TIMEOUT_MS,
    /// The most bytes the body may hold; a provider's reply passes llm/providers.zig's reply_read_cap.
    max_bytes: usize = MAX_FETCH_BYTES,
};

pub const Response = struct {
    status: u16,
    body: []u8, // owned by the caller (present for non-2xx statuses too)
};

pub const Result = (Error || error{OutOfMemory})!Response;

pub const Pins = pin.Pins;

/// One exchange on THIS thread: the host guard has already run and nothing bounds the wait.
/// `muted` is set while the waiting side is giving up, whose own message already said why.
pub fn once(
    gpa: std.mem.Allocator,
    io: std.Io,
    url: []const u8,
    opts: RequestOptions,
    pins: Pins,
    muted: ?*const std.atomic.Value(bool),
) Result {
    var client: std.http.Client = .{ .allocator = gpa, .io = io };
    defer client.deinit();
    if (pins.len != 0) pin.dial(&client, url, pins) catch |e| return failed(url, e, muted, opts.max_bytes);

    // Bounded scratch: a fixed writer returns error.WriteFailed once the body exceeds the cap, aborting
    // the stream instead of growing memory. Page-allocated, so a small response commits its own pages.
    const scratch = fetchPool.bodyScratch(opts.max_bytes) orelse return Error.HttpFailed;
    defer fetchPool.releaseScratch();
    var body: std.Io.Writer = .fixed(scratch[0..opts.max_bytes]);

    const result = client.fetch(.{
        .location = .{ .url = url },
        .method = opts.method,
        .payload = opts.payload,
        .extra_headers = opts.extra_headers,
        .response_writer = &body,
        // Refuse redirects: a public first hop must not 30x-bounce to an internal
        // host, which would slip past the pre-fetch host check in net.zig.
        .redirect_behavior = .not_allowed,
    }) catch |e| return failed(url, e, muted, opts.max_bytes);

    return .{
        .status = @backingInt(result.status),
        .body = try gpa.dupe(u8, body.buffered()),
    };
}

fn failed(url: []const u8, e: anyerror, muted: ?*const std.atomic.Value(bool), cap: usize) Error {
    if (muted != null and muted.?.load(.acquire)) return Error.HttpFailed;
    var sb: shown.Buf = undefined;
    if (e == error.WriteFailed) {
        report.err("response from {s} exceeds the {d}-byte fetch cap\n", .{ shown.of(&sb, url), cap });
    } else {
        report.err("HTTP request failed for {s}: {s}\n", .{ shown.of(&sb, url), @errorName(e) });
    }
    return Error.HttpFailed;
}

/// One exchange in flight on a concurrent task, so the waiting side can stop it.
const Task = struct {
    gpa: std.mem.Allocator,
    io: std.Io,
    url: []const u8,
    opts: RequestOptions,
    pins: Pins,
    muted: std.atomic.Value(bool) = .init(false),
    done: std.Io.Event = .unset,
    out: Result = Error.HttpFailed,

    fn run(self: *Task) void {
        self.out = once(self.gpa, self.io, self.url, self.opts, self.pins, &self.muted);
        self.done.set(self.io);
    }
};

/// `once` under `opts.timeout_ms`. Falls back to an unbounded call on this thread only where
/// the Io cannot spawn — there is then nothing left to wait on the exchange's behalf.
pub fn deadlined(gpa: std.mem.Allocator, io: std.Io, url: []const u8, opts: RequestOptions, pins: Pins) Result {
    if (opts.timeout_ms == 0) return once(gpa, io, url, opts, pins, null);
    var task = Task{ .gpa = gpa, .io = io, .url = url, .opts = opts, .pins = pins };
    var fut = io.concurrent(Task.run, .{&task}) catch return once(gpa, io, url, opts, pins, null);
    defer report.flushDeferred();
    const budget: std.Io.Clock.Duration = .{ .raw = .fromMilliseconds(opts.timeout_ms), .clock = .awake };
    const deadline: std.Io.Clock.Timestamp = .fromNow(io, budget);
    while (!task.done.isSet()) {
        task.done.waitTimeout(io, .{ .deadline = deadline }) catch |e| {
            // Timeout also fires on a spurious wakeup, so the clock has the last word;
            // Canceled is our own caller giving up, and ends the wait at once.
            if (e == error.Timeout and deadline.durationFromNow(io).raw.nanoseconds > 0) continue;
            return abandon(&task, &fut, e == error.Timeout);
        };
    }
    fut.await(io);
    return task.out;
}

/// Stop a task, drop whatever it managed to buy, and say so — unless our own caller cancelled
/// us, in which case the answer is nobody's news.
fn abandon(task: *Task, fut: *std.Io.Future(void), timed_out: bool) Result {
    task.muted.store(true, .release);
    fut.cancel(task.io);
    if (task.out) |res| task.gpa.free(res.body) else |_| {}
    if (!timed_out) return Error.HttpFailed;
    var sb: shown.Buf = undefined;
    report.err("no answer from {s} within {d}s\n", .{ shown.of(&sb, task.url), task.opts.timeout_ms / 1000 });
    return Error.TimedOut;
}
