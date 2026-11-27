// Walks common/fixtures/pair/codes.json and addresses.json (contracts/pair §7–§8): every code
// decodes to its payload, round-trips, or fails with its reason; every fingerprint normalizes and
// every verification code matches; and every link id and URL is or is not a pair address.
const std = @import("std");
const codes = @import("../../src/pair/codes/codes.zig");
const verify = @import("../../src/pair/codes/verify.zig");
const address = @import("../../src/pair/address.zig");
const config = @import("../../src/pair/config.zig");
const fx = @import("../fixture_corpus.zig");
const testing = std.testing;

fn kindOf(c: std.json.Value) codes.Kind {
    return if (std.mem.eql(u8, fx.memberStr(c, "kind").?, "offer")) .offer else .answer;
}

fn samePayload(p: codes.Payload, want: std.json.Value, kind: codes.Kind) bool {
    const secret_ok = kind == .answer or std.mem.eql(u8, p.secret, fx.memberStr(want, "secret").?);
    return secret_ok and std.mem.eql(u8, p.sdp, fx.memberStr(want, "sdp").?) and std.mem.eql(u8, p.name, fx.memberStr(want, "name") orelse "");
}

test "pair codes corpus: decode, roundTrip and malformed" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/codes.json");
    for (fx.member(doc, "decode").?.array.items) |c| {
        const kind = kindOf(c);
        w.walked += 1;
        var p = codes.decode(testing.allocator, kind, fx.memberStr(c, "code").?) catch |e| {
            w.fail("codes decode {s}: {s}\n", .{ fx.memberStr(c, "name").?, @errorName(e) });
            continue;
        };
        defer p.deinit(testing.allocator);
        if (!samePayload(p, fx.member(c, "payload").?, kind)) w.fail("codes decode {s}: payload differs\n", .{fx.memberStr(c, "name").?});
    }
    for (fx.member(doc, "roundTrip").?.array.items) |c| {
        const kind = kindOf(c);
        const pay = fx.member(c, "payload").?;
        const code = try codes.encode(testing.allocator, kind, fx.memberStr(pay, "sdp").?, fx.memberStr(pay, "secret") orelse "", fx.memberStr(pay, "name") orelse "");
        defer testing.allocator.free(code);
        var p = try codes.decode(testing.allocator, kind, code);
        defer p.deinit(testing.allocator);
        w.walked += 1;
        if (!samePayload(p, pay, kind)) w.fail("codes roundTrip {s}: payload differs\n", .{@tagName(kind)});
    }
    for (fx.member(doc, "malformed").?.array.items) |c| {
        const kind = kindOf(c);
        const want = fx.memberStr(c, "error").?;
        const code = if (fx.member(c, "fill")) |n| blk: {
            const prefix = codes.prefixOf(kind);
            const s = try a.alloc(u8, prefix.len + @as(usize, @intCast(n.integer)));
            @memcpy(s[0..prefix.len], prefix);
            @memset(s[prefix.len..], 'A');
            break :blk s;
        } else fx.memberStr(c, "code").?;
        w.walked += 1;
        if (codes.decode(testing.allocator, kind, code)) |p| {
            var q = p;
            q.deinit(testing.allocator);
            w.fail("codes malformed {s}: decoded, want {s}\n", .{ fx.memberStr(c, "name").?, want });
        } else |e| if (!std.mem.eql(u8, @errorName(e), want)) w.fail("codes malformed {s}: {s}, want {s}\n", .{ fx.memberStr(c, "name").?, @errorName(e), want });
    }
    try w.report("pair codes");
}

test "pair codes corpus: fingerprints and verification codes" {
    var w = fx.Walk.start();
    defer w.stop();
    const doc = try fx.loadJson(w.alloc(), w.io(), "pair/codes.json");
    for (fx.member(doc, "fingerprints").?.array.items) |c| {
        var buf: verify.FingerprintBuf = undefined;
        const got = verify.sdpFingerprint(&buf, fx.memberStr(c, "sdp").?);
        const want = fx.memberStr(c, "fingerprint");
        w.walked += 1;
        const same = if (want) |x| got != null and std.mem.eql(u8, got.?, x) else got == null;
        if (!same) w.fail("codes fingerprints {s}: {s}\n", .{ fx.memberStr(c, "name").?, got orelse "null" });
    }
    for (fx.member(doc, "verify").?.array.items) |c| {
        var out: [config.verify_digits]u8 = undefined;
        const got = verify.verificationCode(&out, fx.memberStr(c, "a").?, fx.memberStr(c, "b").?);
        w.walked += 1;
        if (!std.mem.eql(u8, got, fx.memberStr(c, "code").?)) w.fail("codes verify: {s}, want {s}\n", .{ got, fx.memberStr(c, "code").? });
    }
    try w.report("pair verify");
}

test "pair addresses corpus: link ids and pair addresses" {
    var w = fx.Walk.start();
    defer w.stop();
    const doc = try fx.loadJson(w.alloc(), w.io(), "pair/addresses.json");
    for (fx.member(doc, "linkIds").?.array.items) |c| {
        var buf: address.Buf = undefined;
        const got = address.pairAddress(&buf, fx.memberStr(c, "linkId").?);
        const want = fx.memberStr(c, "address");
        w.walked += 1;
        const same = if (want) |x| got != null and std.mem.eql(u8, got.?, x) else got == null;
        if (!same) w.fail("addresses linkIds '{s}': {s}\n", .{ fx.memberStr(c, "linkId").?, got orelse "null" });
    }
    for (fx.member(doc, "addresses").?.array.items) |c| {
        const url = fx.memberStr(c, "url").?;
        w.walked += 1;
        if (address.isPairAddress(url) != fx.member(c, "pair").?.bool) w.fail("addresses '{s}': wrong verdict\n", .{url});
    }
    for (fx.member(doc, "stun").?.array.items) |c| {
        const text = fx.memberStr(c, "stun").?;
        w.walked += 1;
        if (config.isStunAddress(text) != fx.member(c, "valid").?.bool) w.fail("stun '{s}': wrong verdict\n", .{text});
    }
    for (fx.member(doc, "turn").?.array.items) |c| {
        const text = fx.memberStr(c, "turn").?;
        w.walked += 1;
        if (config.isTurnAddress(text) != fx.member(c, "valid").?.bool) w.fail("turn '{s}': wrong verdict\n", .{text});
    }
    try w.report("pair addresses");
}
