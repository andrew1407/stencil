//! Child processes (ffmpeg, the clipboard helpers, the apps the console opens) spawned WITHOUT
//! the user's credentials: `STENCIL_LLM_API_KEY` and its siblings, and the server tokens — nothing
//! the CLI execs has any business inheriting them. A helper runs under a deadline that kills
//! it; a launched app is left to run.
const std = @import("std");
const builtin = @import("builtin");
const report = @import("../report/report.zig");

/// ms an ffmpeg frame grab or ffprobe read may run: a remote clip is already a local file by
/// then, so this bounds decoding alone.
pub const media_timeout_ms: u32 = 60_000;
/// ms a clipboard helper (osascript, pbcopy, wl-paste, xclip, powershell) may run.
pub const helper_timeout_ms: u32 = 10_000;
/// Bytes of a child's stderr kept: what an error line quotes is far less, and past it the run fails.
pub const stderr_cap: usize = 1 << 20;

const llm_prefix = "STENCIL_LLM_";
const server_token_keys = [_][]const u8{ "STENCIL_SERVER_TOKEN", "STENCIL_SERVER_TOKENS" };

/// The parent environment, captured once by main(). Null in tests and other embedders, and
/// then a child simply inherits the process environment as `std.process.run` would.
var parent_env: ?*const std.process.Environ.Map = null;

pub fn captureEnv(map: *const std.process.Environ.Map) void {
    parent_env = map;
}

/// One variable of the captured parent environment, null before main() captured it.
pub fn parentVar(key: []const u8) ?[]const u8 {
    return if (parent_env) |m| m.get(key) else null;
}

pub const RunError = std.process.RunError || std.mem.Allocator.Error || error{TimedOut};

/// `std.process.run`, with the credentials taken out of the child's environment, its stdout held
/// to `stdout_cap` bytes and its stderr to `stderr_cap`, and the child killed once `timeout_ms`
/// (0 = none) has passed; `TimedOut` has already said so.
pub fn run(
    gpa: std.mem.Allocator,
    io: std.Io,
    options: std.process.RunOptions,
    timeout_ms: u32,
    stdout_cap: usize,
) RunError!std.process.RunResult {
    var env = try scrubbedEnv(gpa);
    defer if (env) |*m| m.deinit();
    var opts = options;
    opts.stdout_limit = .limited(stdout_cap);
    opts.stderr_limit = .limited(stderr_cap);
    if (env) |*m| opts.environ_map = m;
    if (timeout_ms != 0) {
        const budget: std.Io.Clock.Duration = .{ .raw = .fromMilliseconds(timeout_ms), .clock = .awake };
        opts.timeout = .{ .deadline = .fromNow(io, budget) };
    }
    return std.process.run(gpa, io, opts) catch |e| {
        if (e != error.Timeout) return e;
        const tool = std.fs.path.basename(options.argv[0]);
        report.err("{s} did not finish within {d}s — stopped\n", .{ tool, (timeout_ms + 999) / 1000 });
        return error.TimedOut;
    };
}

pub const LaunchError = std.process.SpawnError || std.mem.Allocator.Error;

/// What is started for `argv`: on POSIX a shell that backgrounds it and exits at once, so the app
/// is reparented and leaves no zombie behind the console; elsewhere `argv` itself.
pub fn detachedArgv(gpa: std.mem.Allocator, argv: []const []const u8) std.mem.Allocator.Error![]const []const u8 {
    if (builtin.os.tag == .windows) return gpa.dupe([]const u8, argv);
    const head = [_][]const u8{ "/bin/sh", "-c", "\"$@\" &", "stencil-launch" };
    return std.mem.concat(gpa, []const u8, &.{ &head, argv });
}

/// Start `argv` and leave it running: a GUI app or an OS opener the console hands a file or a
/// URL to outlives the command. The same scrubbed environment, no stdio of ours lent.
pub fn launch(gpa: std.mem.Allocator, io: std.Io, argv: []const []const u8) LaunchError!void {
    var env = try scrubbedEnv(gpa);
    defer if (env) |*m| m.deinit();
    const run_argv = try detachedArgv(gpa, argv);
    defer gpa.free(run_argv);
    var child = try std.process.spawn(io, .{
        .argv = run_argv,
        .environ_map = if (env) |*m| m else null,
        .stdin = .ignore,
        .stdout = .ignore,
        .stderr = .ignore,
    });
    _ = child.wait(io) catch {}; // the shell is gone the moment it has backgrounded the app
}

test "a launch goes through a shell that backgrounds the app and exits" {
    const a = testing.allocator;
    const argv = try detachedArgv(a, &.{ "open", "x.stencil" });
    defer a.free(argv);
    if (builtin.os.tag == .windows) {
        try testing.expectEqual(@as(usize, 2), argv.len);
    } else {
        try testing.expectEqual(@as(usize, 6), argv.len);
        try testing.expectEqualStrings("/bin/sh", argv[0]);
        try testing.expectEqualStrings("\"$@\" &", argv[2]);
        try testing.expectEqualStrings("open", argv[4]);
        try testing.expectEqualStrings("x.stencil", argv[5]);
    }
}

/// A copy of the captured environment without the credentials; null when none was captured.
fn scrubbedEnv(gpa: std.mem.Allocator) !?std.process.Environ.Map {
    const src = parent_env orelse return null;
    var map: std.process.Environ.Map = .init(gpa);
    errdefer map.deinit();
    for (src.keys(), src.values()) |k, v| {
        if (std.ascii.startsWithIgnoreCase(k, llm_prefix) or isServerToken(k)) continue;
        try map.put(k, v);
    }
    return map;
}

fn isServerToken(key: []const u8) bool {
    for (server_token_keys) |k| if (std.ascii.eqlIgnoreCase(key, k)) return true;
    return false;
}

const testing = std.testing;

test "scrubbedEnv drops every STENCIL_LLM_* key and the server tokens, and keeps the rest" {
    const a = testing.allocator;
    var env: std.process.Environ.Map = .init(a);
    defer env.deinit();
    try env.put("PATH", "/usr/bin");
    try env.put("STENCIL_LLM_API_KEY", "sk-secret");
    try env.put("STENCIL_LLM_SERVER_TOKEN", "tok");
    try env.put("stencil_llm_base_url", "http://localhost:1234/v1"); // Windows keys fold case
    try env.put("STENCIL_SERVER_TOKEN", "srv");
    try env.put("STENCIL_SERVER_TOKENS", "http://h=srv");
    try env.put("STENCIL_SERVER_URL", "http://h"); // not a credential

    captureEnv(&env);
    defer parent_env = null;
    var scrubbed = (try scrubbedEnv(a)).?;
    defer scrubbed.deinit();

    try testing.expectEqualStrings("/usr/bin", scrubbed.get("PATH").?);
    try testing.expect(scrubbed.get("STENCIL_LLM_API_KEY") == null);
    try testing.expect(scrubbed.get("STENCIL_LLM_SERVER_TOKEN") == null);
    try testing.expect(scrubbed.get("stencil_llm_base_url") == null);
    try testing.expect(scrubbed.get("STENCIL_SERVER_TOKEN") == null);
    try testing.expect(scrubbed.get("STENCIL_SERVER_TOKENS") == null);
    try testing.expectEqual(@as(usize, 2), scrubbed.keys().len);
}

test "a spawned child's own environment holds the rest and none of the credentials" {
    if (builtin.os.tag == .windows) return error.SkipZigTest;
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var env: std.process.Environ.Map = .init(a);
    defer env.deinit();
    try env.put("STENCIL_KEPT", "kept-value");
    try env.put("STENCIL_LLM_API_KEY", "sk-child-must-not-see");
    try env.put("STENCIL_SERVER_TOKEN", "srv-child-must-not-see");
    captureEnv(&env);
    defer parent_env = null;
    const got = try run(a, threaded.io(), .{ .argv = &.{"/usr/bin/env"} }, helper_timeout_ms, 1 << 16);
    defer a.free(got.stdout);
    defer a.free(got.stderr);
    try testing.expect(std.mem.indexOf(u8, got.stdout, "STENCIL_KEPT=kept-value\n") != null);
    try testing.expect(std.mem.indexOf(u8, got.stdout, "must-not-see") == null);
}

test "no captured environment means no replacement map (plain inheritance)" {
    parent_env = null;
    try testing.expect((try scrubbedEnv(testing.allocator)) == null);
}

test "a child past its deadline is killed and reported, not waited on" {
    if (builtin.os.tag == .windows) return error.SkipZigTest;
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const Sink = struct {
        var line: [128]u8 = undefined;
        var len: usize = 0;
        fn emit(_: *anyopaque, _: report.Severity, msg: []const u8) void {
            len = @min(msg.len, line.len);
            @memcpy(line[0..len], msg[0..len]);
        }
    };
    var ctx: u8 = 0;
    report.install(.{ .ctx = &ctx, .emitFn = Sink.emit });
    defer report.uninstall();

    const start = std.Io.Clock.awake.now(io);
    try testing.expectError(error.TimedOut, run(a, io, .{ .argv = &.{ "/bin/sleep", "30" } }, 100, 0));
    const took = start.durationTo(std.Io.Clock.awake.now(io)).toMilliseconds();
    try testing.expect(took < 10_000);
    try testing.expectEqualStrings("sleep did not finish within 1s — stopped\n", Sink.line[0..Sink.len]);

    const ok = try run(a, io, .{ .argv = &.{ "/bin/sleep", "0" } }, 5_000, 0);
    defer a.free(ok.stdout);
    defer a.free(ok.stderr);
    try testing.expectEqual(std.process.Child.Term{ .exited = 0 }, ok.term);
}

test "a child's output past its cap ends the run instead of growing without bound" {
    if (builtin.os.tag == .windows) return error.SkipZigTest;
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const loud = [_][]const u8{ "/bin/sh", "-c", "head -c 4096 /dev/zero" };
    try testing.expectError(error.StreamTooLong, run(a, io, .{ .argv = &loud }, 5_000, 1024));
    const fits = try run(a, io, .{ .argv = &loud }, 5_000, 8192);
    defer a.free(fits.stdout);
    defer a.free(fits.stderr);
    try testing.expectEqual(@as(usize, 4096), fits.stdout.len);
    const noisy = [_][]const u8{ "/bin/sh", "-c", "head -c 2000000 /dev/zero >&2" };
    try testing.expectError(error.StreamTooLong, run(a, io, .{ .argv = &noisy }, 5_000, 0));
}
