//! The server client's road to a pair address (contracts/pair/pair-contract.md §1, §7): a request
//! carried over the tunnel and waited on under the caller's watch, the live feed's events and the
//! host's focus. Nothing here resolves a name: a pair address only ever reaches the tunnel.
const std = @import("std");
const address = @import("../address.zig");
const job = @import("../../net/job.zig");
const tunnelMod = @import("../guest/tunnel.zig");
const focus = @import("../guest/focus.zig");
const chat = @import("../guest/chat.zig");
const pairing = @import("pairing.zig");
const config = @import("../config.zig");

pub const Header = @import("../wire/frame.zig").Header;
pub const Error = error{ NotConnected, Timeout, Ended, Cancelled, TooLarge, BadReply, OutOfMemory };
pub const Result = struct { status: u16, body: []u8 };

/// A pairing is made with its session's allocator, so what the pump's allocator owns is the caller's as it is.
pub fn sameAllocator(a: std.mem.Allocator, b: std.mem.Allocator) bool {
    return a.ptr == b.ptr and a.vtable == b.vtable;
}

/// The tunnel that answers `url`'s origin, under the held lock.
fn tunnelFor(p: *pairing.Pairing, url: []const u8) ?*tunnelMod.Tunnel {
    var buf: address.Buf = undefined;
    const origin = address.originOf(&buf, url) orelse return null;
    const t = p.tunnel orelse return null;
    return if (t.welcomed and std.mem.eql(u8, t.address(), origin)) t else null;
}

/// `url`'s path and its query (without `?`).
fn target(url: []const u8) struct { path: []const u8, query: []const u8 } {
    const after = std.mem.indexOf(u8, url, "://").? + 3;
    const rest = url[after..];
    const start = std.mem.indexOfAny(u8, rest, "/?") orelse return .{ .path = "/", .query = "" };
    const tail = std.mem.sliceTo(rest[start..], '#');
    const q = std.mem.indexOfScalar(u8, tail, '?') orelse return .{ .path = tail, .query = "" };
    return .{ .path = if (q == 0) "/" else tail[0..q], .query = tail[q + 1 ..] };
}

/// The pairing whose tunnel answers `url`, locked; null when none does. A guest's tunnel goes
/// before a host's own, so a process holding both reaches the host as its guest.
fn lockedFor(url: []const u8) ?struct { p: *pairing.Pairing, t: *tunnelMod.Tunnel } {
    for ([_]pairing.Role{ .guest, .host }) |role| for (&pairing.registry) |*slot| {
        const p = slot.load(.acquire) orelse continue;
        p.lock();
        if (p.role == role) if (tunnelFor(p, url)) |t| return .{ .p = p, .t = t };
        p.unlock();
    };
    return null;
}

/// One request to the host `url` names; the body is the caller's (`gpa`), whatever the status.
pub fn exchange(gpa: std.mem.Allocator, url: []const u8, method: []const u8, payload: []const u8, headers: []const Header, waiter: ?job.Waiter) Error!Result {
    const at = target(url);
    const found = lockedFor(url) orelse return error.NotConnected;
    const p = found.p;
    const t = found.t;
    defer p.unlock();
    var call: tunnelMod.Call = .{};
    const deadline = p.now() + (config.Timing{}).requestTimeoutMs;
    while (true) {
        t.start(&call, method, at.path, at.query, headers, payload) catch |e| switch (e) {
            error.Busy => {
                if (p.now() >= deadline) return error.Timeout;
                try round(p, waiter);
                if (p.tunnel != t or !t.welcomed) return error.NotConnected;
                continue;
            },
            error.TooLarge => return error.TooLarge,
            error.OutOfMemory => return error.OutOfMemory,
            else => return error.NotConnected,
        };
        break;
    }
    while (!call.done) round(p, waiter) catch {
        if (call.done) break;
        if (p.tunnel == t) t.abandon(&call);
        return error.Cancelled;
    };
    if (call.failure) |f| {
        p.gpa.free(call.body);
        return switch (f) {
            .timeout => error.Timeout,
            .ended => error.Ended,
            .invalid => error.BadReply,
        };
    }
    std.debug.assert(sameAllocator(gpa, p.gpa));
    return .{ .status = call.status, .body = call.body };
}

/// One pump round waited under the lock, or the caller's beat outside it; `Cancelled` when it gave up.
fn round(p: *pairing.Pairing, waiter: ?job.Waiter) error{Cancelled}!void {
    const w = waiter orelse return p.waitRound(pairing.beat_ms);
    p.unlock();
    const give_up = w.poll(w.ctx, @intCast(job.beat_ms));
    p.lock();
    if (give_up) return error.Cancelled;
}

/// The oldest project event the host sent the tunnel at `base`, owned by `gpa`; `Ended` once
/// no pairing reaches `base`.
pub fn takeEvent(gpa: std.mem.Allocator, base: []const u8) error{ Ended, OutOfMemory }!?[]u8 {
    const found = lockedFor(base) orelse return error.Ended;
    defer found.p.unlock();
    const p = found.p;
    const t = found.t;
    std.debug.assert(sameAllocator(gpa, p.gpa));
    return t.takeEvent();
}

/// The newest focus the host at `base` led to (§6a), owned by `gpa`; null when none came since.
pub fn takeFocus(gpa: std.mem.Allocator, base: []const u8) ?focus.Focus {
    const found = lockedFor(base) orelse return null;
    defer found.p.unlock();
    const p = found.p;
    const t = found.t;
    if (p.role != .guest) return null;
    std.debug.assert(sameAllocator(gpa, p.gpa));
    return t.focus.pop();
}

/// The oldest shared-chat event the host at `base` sent (§6c), owned by `gpa`; null when none waits.
pub fn takeChat(gpa: std.mem.Allocator, base: []const u8) ?chat.Event {
    const found = lockedFor(base) orelse return null;
    defer found.p.unlock();
    if (found.p.role != .guest) return null;
    std.debug.assert(sameAllocator(gpa, found.p.gpa));
    return found.t.chat.pop();
}

test "a pair URL splits into the path and query the tunnel carries" {
    const a = target("https://abcd1234.pair.invalid/projects/p1/files/original?ext=png&w=1#x");
    try std.testing.expectEqualStrings("/projects/p1/files/original", a.path);
    try std.testing.expectEqualStrings("ext=png&w=1", a.query);
    try std.testing.expectEqualStrings("/", target("https://abcd1234.pair.invalid").path);
    try std.testing.expectError(error.NotConnected, exchange(std.testing.allocator, "https://abcd1234.pair.invalid/x", "GET", "", &.{}, null));
}
