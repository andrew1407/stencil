//! A peer's JSON before any parse (contracts/pair/pair-contract.md §4): the nesting cap
//! `caps.maxJsonDepth` (each `[` or `{` one level, a top-level object depth 1, strings skipped), so no
//! parser or writer recurses through a peer's nesting, the value cap `caps.maxJsonValues` (each `[`, `{`
//! and `,` outside a string one), so no parse costs far more than its bytes, and a lone surrogate's
//! escape read as U+FFFD. Browser twin: `jsonOverCaps` in browser/js/net/pair/frames.js.
const std = @import("std");
const config = @import("../config.zig");

/// Whether `bytes` nest at most `caps.maxJsonDepth` levels deep, never close one not open, and hold at most
/// `caps.maxJsonValues` `[`, `{` and `,` outside strings, counted as the browser counts them.
pub fn within(bytes: []const u8, caps: config.Caps) bool {
    const cap: isize = @intCast(@min(caps.maxJsonDepth, 1 << 30));
    var depth: isize = 0;
    var values: usize = 0;
    var in_string = false;
    var i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        const c = bytes[i];
        if (in_string) {
            if (c == '\\') i += 1 else if (c == '"') in_string = false;
            continue;
        }
        switch (c) {
            '"' => in_string = true,
            '[', '{' => {
                depth += 1;
                values += 1;
                if (depth > cap or values > caps.maxJsonValues) return false;
            },
            ',' => {
                values += 1;
                if (values > caps.maxJsonValues) return false;
            },
            ']', '}' => {
                depth -= 1;
                if (depth < 0) return false;
            },
            else => {},
        }
    }
    return true;
}

/// Whether a guest parses the reply to `method` `path` with `status`: all but a 2xx to a GET of a file
/// or a chat picture, whose bytes are the picture's.
pub fn readsJson(method: []const u8, path: []const u8, status: u16) bool {
    if (!std.mem.eql(u8, method, "GET") or status >= 300) return true;
    var parts = std.mem.splitScalar(u8, path, '/');
    var seg: [5][]const u8 = undefined;
    var n: usize = 0;
    while (parts.next()) |p| : (n += 1) {
        if (n == seg.len) return true;
        seg[n] = p;
    }
    if (n != 5 or seg[0].len != 0 or seg[2].len == 0 or seg[4].len == 0) return true;
    const eq = std.mem.eql;
    const file = eq(u8, seg[1], "projects") and eq(u8, seg[3], "files");
    const picture = eq(u8, seg[1], "pair") and eq(u8, seg[2], "chat") and eq(u8, seg[3], "images");
    return !(file or picture);
}

fn unitAt(bytes: []const u8, at: usize) ?u16 {
    if (at + 6 > bytes.len or bytes[at] != '\\' or bytes[at + 1] != 'u') return null;
    return std.fmt.parseInt(u16, bytes[at + 2 .. at + 6], 16) catch null;
}

/// Each `\uD800`–`\uDFFF` escape that is no half of a pair, rewritten in place as `\uFFFD` (the same
/// six bytes), as a JavaScript peer reads it: a strict reader refuses the lone escape (§4).
pub fn mendSurrogates(bytes: []u8) void {
    _ = scan(bytes, true);
}

/// Whether `bytes` hold such an escape, so a caller copies only what it must mend.
pub fn hasLoneSurrogate(bytes: []const u8) bool {
    return scan(@constCast(bytes), false);
}

fn scan(bytes: []u8, comptime mend: bool) bool {
    var lone = false;
    var in_string = false;
    var i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (!in_string or bytes[i] != '\\') {
            if (bytes[i] == '"') in_string = !in_string;
            continue;
        }
        const unit = unitAt(bytes, i) orelse {
            i += 1;
            continue;
        };
        const high = unit >= 0xd800 and unit <= 0xdbff;
        const paired = high and if (unitAt(bytes, i + 6)) |lo| lo >= 0xdc00 and lo <= 0xdfff else false;
        if ((high or (unit >= 0xdc00 and unit <= 0xdfff)) and !paired) {
            lone = true;
            if (mend) @memcpy(bytes[i + 2 ..][0..4], "FFFD");
        }
        i += if (paired) 11 else 5;
    }
    return lone;
}

fn nested(a: std.mem.Allocator, n: usize) ![]u8 {
    const out = try a.alloc(u8, 2 * n);
    @memset(out[0..n], '[');
    @memset(out[n..], ']');
    return out;
}

fn deep(n: usize) config.Caps {
    return .{ .maxJsonDepth = n };
}

fn many(n: usize) config.Caps {
    return .{ .maxJsonValues = n };
}

test "the nesting cap counts each bracket and skips strings" {
    const a = std.testing.allocator;
    const at = try nested(a, 64);
    defer a.free(at);
    try std.testing.expect(within(at, deep(64)));
    const past = try nested(a, 65);
    defer a.free(past);
    try std.testing.expect(!within(past, deep(64)));
    try std.testing.expect(within("{\"a\":\"[[[[\\\"[[\"}", deep(1)));
    try std.testing.expect(!within("{\"a\":{\"b\":[]}}", deep(2)));
    try std.testing.expect(!within("]]]{{{}}}", deep(1)) and !within("{}]{", deep(64)));
}

test "the value cap counts each `[`, `{` and `,` outside a string, as the browser does" {
    try std.testing.expect(within("{\"a\":[1,2]}", many(3)));
    try std.testing.expect(!within("{\"a\":[1,2,3]}", many(3)));
    try std.testing.expect(within("{\"a\":\"[,,,{\"}", many(1)));
}

test "a guest parses every reply but a 2xx to a GET of a file or a chat picture" {
    try std.testing.expect(!readsJson("GET", "/projects/p1/files/original", 200));
    try std.testing.expect(!readsJson("GET", "/pair/chat/images/abcd1234", 200));
    try std.testing.expect(readsJson("GET", "/projects/p1/files/original", 404));
    try std.testing.expect(readsJson("POST", "/projects/p1/files/original", 201));
    try std.testing.expect(readsJson("GET", "/projects/p1", 200) and readsJson("GET", "/projects/p1/files/x/y", 200));
}

test "a lone surrogate's escape reads as U+FFFD, a pair and an escaped backslash as written" {
    try std.testing.expect(!hasLoneSurrogate("{\"a\":\"\\ud83d\\ude00\"}"));
    var text = "{\"a\":\"\\ud800x\\udc00\\ud83d\\ude00\\\\ud800\"}".*;
    mendSurrogates(&text);
    try std.testing.expectEqualStrings("{\"a\":\"\\uFFFDx\\uFFFD\\ud83d\\ude00\\\\ud800\"}", &text);
    const p = try std.json.parseFromSlice(struct { a: []const u8 }, std.testing.allocator, &text, .{});
    defer p.deinit();
    try std.testing.expectEqualStrings("\u{fffd}x\u{fffd}😀\\ud800", p.value.a);
}
