//! The shared server corpus (common/fixtures/server/, its _schema.md) as a client transport: each
//! step's request is held to what the cli sent, then answered through http.judged as the wire would.
const std = @import("std");
const errors = @import("../../src/server/errors.zig");
const http = @import("../../src/server/http.zig");
const Client = @import("../../src/server/rest.zig").Client;
const fx = @import("../fixture_corpus.zig");

pub const base = "http://corpus.test";

pub var exchanges: std.json.Value = .null;
var steps: []const std.json.Value = &.{};
var next: usize = 0;
pub var mismatches: usize = 0;

/// Parse the corpus once into `a` (the walk's arena).
pub fn load(a: std.mem.Allocator, io: std.Io) !void {
    exchanges = try fx.loadJson(a, io, "server/exchanges.json");
}

pub fn caseNamed(name: []const u8) std.json.Value {
    for (exchanges.object.get("cases").?.array.items) |c| {
        if (std.mem.eql(u8, c.object.get("name").?.string, name)) return c;
    }
    std.debug.panic("no exchange case {s}", .{name});
}

pub fn request(name: []const u8) std.json.Value {
    return caseNamed(name).object.get("steps").?.array.items[0].object.get("request").?;
}

pub fn answer(name: []const u8) std.json.Value {
    return caseNamed(name).object.get("steps").?.array.items[0].object.get("response").?;
}

/// Play `names`' steps from now on; `drained()` says every one was asked and matched.
pub fn play(a: std.mem.Allocator, names: []const []const u8) !void {
    var all: std.ArrayList(std.json.Value) = .empty;
    for (names) |n| try all.appendSlice(a, caseNamed(n).object.get("steps").?.array.items);
    steps = all.items;
    next = 0;
    mismatches = 0;
}

pub fn drained() bool {
    return next == steps.len and mismatches == 0;
}

/// A client on `token` whose every request goes through `run`.
pub fn client(gpa: std.mem.Allocator, token: []const u8) !Client {
    return .{
        .gpa = gpa,
        .io = undefined, // the corpus transport never touches it
        .base = try gpa.dupe(u8, base),
        .token = try gpa.dupe(u8, token),
        .auth = try gpa.print("Bearer {s}", .{token}),
        .credential = try gpa.dupe(u8, ""),
        .transport = run,
    };
}

fn miss(comptime fmt: []const u8, args: anytype) void {
    std.debug.print("server corpus: " ++ fmt ++ "\n", args);
    mismatches += 1;
}

pub fn run(gpa: std.mem.Allocator, _: std.Io, url: []const u8, method: std.http.Method, payload: ?[]const u8, headers: []const std.http.Header) errors.TransportError![]u8 {
    if (next >= steps.len) {
        miss("unexpected {s} {s}", .{ @tagName(method), url });
        return errors.Error.HttpFailed;
    }
    const step = steps[next].object;
    next += 1;
    const r = step.get("request").?.object;
    const a = step.get("response").?.object;
    const path = r.get("path").?.string;
    if (!std.mem.eql(u8, @tagName(method), r.get("method").?.string)) miss("{s}: method {s}", .{ path, @tagName(method) });
    const rest = if (std.mem.startsWith(u8, url, base)) url[base.len..] else url;
    const q_at = std.mem.indexOfScalar(u8, rest, '?') orelse rest.len;
    if (!std.mem.eql(u8, rest[0..q_at], path)) miss("{s}: asked {s}", .{ path, rest });
    if (!sameQuery(rest[@min(q_at + 1, rest.len)..], r.get("query"))) miss("{s}: query {s}", .{ path, rest[q_at..] });
    const auth = if (r.get("auth")) |v| v.string else "token";
    if (!std.mem.eql(u8, auth, "none")) {
        const want = if (std.mem.eql(u8, auth, "admin")) exchanges.object.get("admin").?.string else if (std.mem.eql(u8, auth, "wrong")) "tok-wrong" else exchanges.object.get("token").?.string;
        if (!hasBearer(headers, want)) miss("{s}: bearer is not {s}", .{ path, want });
    }
    if (!sameBody(gpa, payload, r)) miss("{s}: body {?s}", .{ path, payload });
    return http.judged(gpa, @intCast(a.get("status").?.integer), try answerBody(gpa, a));
}

fn hasBearer(headers: []const std.http.Header, token: []const u8) bool {
    for (headers) |h| {
        if (std.ascii.eqlIgnoreCase(h.name, "authorization") and std.mem.startsWith(u8, h.value, "Bearer ") and
            std.mem.eql(u8, h.value["Bearer ".len..], token)) return true;
    }
    return false;
}

fn sameQuery(raw: []const u8, want: ?std.json.Value) bool {
    var n: usize = 0;
    var it = std.mem.tokenizeScalar(u8, raw, '&');
    while (it.next()) |pair| : (n += 1) {
        const eq = std.mem.indexOfScalar(u8, pair, '=') orelse return false;
        const w = want orelse return false;
        const v = w.object.get(pair[0..eq]) orelse return false;
        var buf: [256]u8 = undefined;
        if (pair.len - eq - 1 > buf.len) return false;
        const decoded = std.Uri.percentDecodeBackwards(&buf, pair[eq + 1 ..]);
        if (!std.mem.eql(u8, decoded, v.string)) return false;
    }
    return n == if (want) |w| w.object.count() else 0;
}

fn sameBody(gpa: std.mem.Allocator, payload: ?[]const u8, r: std.json.ObjectMap) bool {
    if (r.get("json")) |want| {
        const got = std.json.parseFromSlice(std.json.Value, gpa, payload orelse return false, .{}) catch return false;
        defer got.deinit();
        return jsonEql(want, got.value);
    }
    if (r.get("bodyHex")) |hex| {
        var buf: [256]u8 = undefined;
        const want = std.fmt.hexToBytes(&buf, hex.string) catch return false;
        return std.mem.eql(u8, want, payload orelse return false);
    }
    return payload == null;
}

fn answerBody(gpa: std.mem.Allocator, a: std.json.ObjectMap) ![]u8 {
    if (a.get("json")) |j| return std.json.Stringify.valueAlloc(gpa, j, .{});
    const hex = if (a.get("bodyHex")) |h| h.string else "";
    const out = try gpa.alloc(u8, hex.len / 2);
    _ = std.fmt.hexToBytes(out, hex) catch unreachable;
    return out;
}

/// Deep equality of two JSON values, objects compared as key sets.
pub fn jsonEql(a: std.json.Value, b: std.json.Value) bool {
    switch (a) {
        .object => |o| {
            if (b != .object or b.object.count() != o.count()) return false;
            var it = o.iterator();
            while (it.next()) |e| if (!jsonEql(e.value_ptr.*, b.object.get(e.key_ptr.*) orelse return false)) return false;
            return true;
        },
        .array => |arr| {
            if (b != .array or b.array.items.len != arr.items.len) return false;
            for (arr.items, b.array.items) |x, y| if (!jsonEql(x, y)) return false;
            return true;
        },
        .string => |s| return b == .string and std.mem.eql(u8, s, b.string),
        .integer => |i| return b == .integer and b.integer == i,
        .bool => |v| return b == .bool and b.bool == v,
        .null => return b == .null,
        else => return false,
    }
}
