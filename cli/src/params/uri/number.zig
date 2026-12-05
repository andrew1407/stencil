//! The launch URI's two JavaScript readings (text.zig): `Number(string)` — hex, octal and
//! binary prefixes, exponents and `Infinity` are numbers, a `_` separator or a non-ASCII digit
//! is not — and the UTF-8 decode URLSearchParams applies, each as browser/js/core/launch/query.js
//! meets it; pystencil's twin is pystencil/pystencil/cli/launch/number.py.
const std = @import("std");

/// ECMAScript WhiteSpace and LineTerminator in UTF-8: what `Number()` skips at either end.
const js_space = [_][]const u8{
    " ",        "\t",       "\n",       "\x0b",     "\x0c",     "\r",
    "\u{a0}",   "\u{1680}", "\u{2000}", "\u{2001}", "\u{2002}", "\u{2003}",
    "\u{2004}", "\u{2005}", "\u{2006}", "\u{2007}", "\u{2008}", "\u{2009}",
    "\u{200a}", "\u{2028}", "\u{2029}", "\u{202f}", "\u{205f}", "\u{3000}",
    "\u{feff}",
};

pub fn jsTrim(v: []const u8) []const u8 {
    var s = v;
    outer: while (true) {
        for (js_space) |w| if (std.mem.startsWith(u8, s, w)) {
            s = s[w.len..];
            continue :outer;
        };
        for (js_space) |w| if (std.mem.endsWith(u8, s, w)) {
            s = s[0 .. s.len - w.len];
            continue :outer;
        };
        return s;
    }
}

/// `Number(v)`: NaN where JavaScript gives NaN, 0 for a blank string.
pub fn jsNumber(v: []const u8) f64 {
    const s = jsTrim(v);
    const nan = std.math.nan(f64);
    if (s.len == 0) return 0;
    const unsigned = if (s[0] == '+' or s[0] == '-') s[1..] else s;
    if (std.mem.eql(u8, unsigned, "Infinity")) return if (s[0] == '-') -std.math.inf(f64) else std.math.inf(f64);
    if (s.len >= 2 and s[0] == '0') {
        const radix: u8 = switch (s[1]) {
            'x', 'X' => 16,
            'o', 'O' => 8,
            'b', 'B' => 2,
            else => 0,
        };
        if (radix != 0) {
            if (s.len == 2) return nan;
            var n: f64 = 0;
            for (s[2..]) |c| {
                const d = std.fmt.charToDigit(c, radix) catch return nan;
                n = n * @as(f64, @floatFromInt(radix)) + @as(f64, @floatFromInt(d));
            }
            return n;
        }
    }
    if (!decimalShape(unsigned)) return nan;
    return std.fmt.parseFloat(f64, s) catch nan;
}

/// `(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?`, ASCII digits only.
fn decimalShape(s: []const u8) bool {
    var i: usize = 0;
    var int: usize = 0;
    while (i < s.len and std.ascii.isDigit(s[i])) : (i += 1) int += 1;
    var frac: usize = 0;
    if (i < s.len and s[i] == '.') {
        i += 1;
        while (i < s.len and std.ascii.isDigit(s[i])) : (i += 1) frac += 1;
    }
    if (int + frac == 0) return false;
    if (i < s.len and (s[i] == 'e' or s[i] == 'E')) {
        i += 1;
        if (i < s.len and (s[i] == '+' or s[i] == '-')) i += 1;
        var exp: usize = 0;
        while (i < s.len and std.ascii.isDigit(s[i])) : (i += 1) exp += 1;
        if (exp == 0) return false;
    }
    return i == s.len;
}

/// Bytes decoded as the WHATWG UTF-8 decoder does: each maximal invalid subpart becomes U+FFFD.
pub fn wellFormed(a: std.mem.Allocator, s: []const u8) ![]const u8 {
    if (std.unicode.utf8ValidateSlice(s)) return s;
    var out: std.ArrayList(u8) = .empty;
    var i: usize = 0;
    while (i < s.len) {
        const n: usize = switch (s[i]) {
            0x00...0x7f => 1,
            0xc2...0xdf => 2,
            0xe0...0xef => 3,
            0xf0...0xf4 => 4,
            else => 0,
        };
        var k: usize = 1;
        while (k < n and i + k < s.len and continues(s[i], k, s[i + k])) k += 1;
        try out.appendSlice(a, if (n != 0 and k == n) s[i .. i + n] else "\u{fffd}");
        i += k;
    }
    return out.items;
}

fn continues(lead: u8, k: usize, b: u8) bool {
    if (k > 1) return b >= 0x80 and b <= 0xbf;
    const lo: u8 = switch (lead) {
        0xe0 => 0xa0,
        0xf0 => 0x90,
        else => 0x80,
    };
    const hi: u8 = switch (lead) {
        0xed => 0x9f,
        0xf4 => 0x8f,
        else => 0xbf,
    };
    return b >= lo and b <= hi;
}

const testing = std.testing;

test "jsNumber reads a string as JavaScript's Number() does" {
    try testing.expectEqual(@as(f64, 16), jsNumber("0x10"));
    try testing.expectEqual(@as(f64, 5), jsNumber("0B101"));
    try testing.expectEqual(@as(f64, 1000), jsNumber("1e3"));
    try testing.expectEqual(@as(f64, 0.5), jsNumber(".5"));
    try testing.expectEqual(@as(f64, 5), jsNumber("5."));
    try testing.expectEqual(@as(f64, 3), jsNumber(" +3\u{a0}"));
    try testing.expectEqual(@as(f64, 0), jsNumber(" "));
    try testing.expect(std.math.isInf(jsNumber("-Infinity")));
    for ([_][]const u8{ "1_000", "\u{663}", "inf", "nan", "-0x10", "0x", "1e", ".", "0x1g", "--1" }) |v|
        try testing.expect(std.math.isNan(jsNumber(v)));
}

test "wellFormed replaces each maximal invalid subpart with one U+FFFD" {
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    try testing.expectEqualStrings("ok\u{e9}", try wellFormed(a, "ok\u{e9}"));
    try testing.expectEqualStrings("\u{fffd}", try wellFormed(a, "\xff"));
    try testing.expectEqualStrings("\u{fffd}A", try wellFormed(a, "\xe2\x82A"));
    try testing.expectEqualStrings("\u{fffd}\u{fffd}", try wellFormed(a, "\xc0\xaf"));
    try testing.expectEqualStrings("\u{fffd}\u{fffd}", try wellFormed(a, "\xed\xa0"));
}
