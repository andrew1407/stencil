// Walks common/fixtures/pair/frames.json (contracts/pair/pair-contract.md §3–§4) against the cli's
// wire: every frame encodes and decodes to its bytes, every malformed one fails with its close
// code, a message chunks as the endpoint cuts it, and each receive sequence yields its messages or its error.
// And a sweep the corpus cannot list: each frame cut at every length, and with every byte changed.
const std = @import("std");
const frame = @import("../../src/pair/wire/frame.zig");
const reassembler = @import("../../src/pair/wire/reassembler.zig");
const responder = @import("../../src/pair/host/responder.zig");
const config = @import("../../src/pair/config.zig");
const fx = @import("../fixture_corpus.zig");
const m = @import("match.zig");
const rig = @import("rig.zig");
const testing = std.testing;

fn typeOf(name: []const u8) config.FrameType {
    return std.meta.stringToEnum(config.FrameType, name).?;
}

test "pair frames corpus: encode, decodeErrors, chunk and bodies" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/frames.json");
    for (fx.member(doc, "encode").?.array.items) |c| {
        const f = fx.member(c, "frame").?;
        const want = try m.hex(a, fx.memberStr(c, "hex").?);
        const got = try rig.encode(a, .{ .type = typeOf(fx.memberStr(f, "type").?), .stream = @intCast(fx.member(f, "stream").?.integer), .fin = fx.member(f, "fin").?.bool, .payload = try m.hex(a, fx.memberStr(f, "payloadHex").?) });
        w.walked += 1;
        if (!std.mem.eql(u8, got, want)) w.fail("frames encode {s}: bytes differ\n", .{fx.memberStr(c, "name").?});
        const back = try frame.decode(want, .{});
        const same = back.type == typeOf(fx.memberStr(f, "type").?) and std.mem.eql(u8, back.payload, try m.hex(a, fx.memberStr(f, "payloadHex").?));
        if (!same or back.stream != @as(u32, @intCast(fx.member(f, "stream").?.integer)) or back.fin != fx.member(f, "fin").?.bool)
            w.fail("frames encode {s}: decode differs\n", .{fx.memberStr(c, "name").?});
    }
    for (fx.member(doc, "decodeErrors").?.array.items) |c| {
        const bytes = try m.hex(a, fx.memberStr(c, "hex").?);
        const want = fx.memberStr(c, "error").?;
        w.walked += 1;
        if (frame.decode(bytes, m.capsOf(fx.member(c, "caps")))) |_| {
            w.fail("frames decodeErrors {s}: decoded, want {s}\n", .{ fx.memberStr(c, "name").?, want });
        } else |e| if (!std.mem.eql(u8, @tagName(frame.closeFor(e)), want)) w.fail("frames decodeErrors {s}: {s}, want {s}\n", .{ fx.memberStr(c, "name").?, @errorName(e), want });
    }
    for (fx.member(doc, "chunk").?.array.items) |c| {
        const frames = try rig.chunkMessage(a, typeOf(fx.memberStr(c, "type").?), @intCast(fx.member(c, "stream").?.integer), try m.hex(a, fx.memberStr(c, "bytesHex").?), @intCast(fx.member(c, "maxChunk").?.integer));
        const want = fx.member(c, "framesHex").?.array.items;
        w.walked += 1;
        var same = frames.len == want.len;
        if (same) for (frames, want) |g, x| {
            same = same and std.mem.eql(u8, g, try m.hex(a, x.string));
        };
        if (!same) w.fail("frames chunk {s}: frames differ\n", .{fx.memberStr(c, "name").?});
    }
    for (fx.member(doc, "bodies").?.array.items) |c| {
        const got = try frame.streamBody(a, fx.memberStr(c, "headText").?, try m.hex(a, fx.memberStr(c, "bodyHex").?));
        w.walked += 1;
        if (!std.mem.eql(u8, got, try m.hex(a, fx.memberStr(c, "hex").?))) w.fail("frames bodies {s}: bytes differ\n", .{fx.memberStr(c, "name").?});
    }
    try w.report("pair frames");
}

const Ctx = struct {
    awaiting: []const u32,
    admitted: bool,
    /// A case's `pictures`: the awaited streams that asked a chat picture, held to `caps.maxChatImageBytes`.
    pictures: []const u32 = &.{},
    caps: config.Caps = .{},
    fn bodyCap(p: ?*anyopaque, s: u32) usize {
        const self: *Ctx = @ptrCast(@alignCast(p.?));
        return if (std.mem.indexOfScalar(u32, self.pictures, s) != null) self.caps.maxChatImageBytes else self.caps.maxBodyBytes;
    }
    fn isAwaiting(p: ?*anyopaque, s: u32) bool {
        const self: *Ctx = @ptrCast(@alignCast(p.?));
        return std.mem.indexOfScalar(u32, self.awaiting, s) != null;
    }
    fn isAdmitted(p: ?*anyopaque) bool {
        const self: *Ctx = @ptrCast(@alignCast(p.?));
        return self.admitted;
    }
    /// A case's `access: "view"`: the body of a request a viewer may not make is dropped as it arrives.
    fn viewerWants(_: ?*anyopaque, method: []const u8, path: []const u8) bool {
        return responder.viewerMay(method, path);
    }
};

/// The messages a receive case yields, as JSON values the corpus can be matched against.
fn yielded(a: std.mem.Allocator, msg: *reassembler.Message) !std.json.Value {
    var o: std.json.ObjectMap = .empty;
    try o.put(a, "type", .{ .string = @tagName(msg.type) });
    try o.put(a, "stream", .{ .integer = msg.stream });
    if (msg.doc) |d| {
        const v = try std.json.parseFromSliceLeaky(std.json.Value, a, try std.json.Stringify.valueAlloc(a, d.value, .{}), .{});
        try o.put(a, if (msg.type == .request or msg.type == .response) "head" else "json", v);
        if (msg.type == .request or msg.type == .response) {
            const hx = try a.alloc(u8, msg.body.len * 2);
            for (msg.body, 0..) |b, i| _ = try std.fmt.bufPrint(hx[2 * i ..][0..2], "{x:0>2}", .{b});
            try o.put(a, "bodyHex", .{ .string = hx });
            if (msg.bodiless) try o.put(a, "dropped", .{ .bool = true });
        }
    }
    return .{ .object = o };
}

test "pair frames corpus: every receive sequence yields its messages or its close code" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/frames.json");
    for (fx.member(doc, "receive").?.array.items) |c| {
        const name = fx.memberStr(c, "name").?;
        const caps = m.capsOf(fx.member(c, "caps"));
        var ctx = Ctx{ .awaiting = try m.streams(a, fx.member(c, "awaiting")), .admitted = if (fx.member(c, "admitted")) |v| v.bool else true, .pictures = try m.streams(a, fx.member(c, "pictures")), .caps = caps };
        const viewer = std.mem.eql(u8, fx.memberStr(c, "access") orelse "edit", "view");
        // The case is one link, so its own unfinished requests or responses are the whole pool (§4).
        var pool = reassembler.Pool{ .cap = caps.maxGuestBytes };
        var rx = reassembler.Reassembler{ .gpa = testing.allocator, .role = if (std.mem.eql(u8, fx.memberStr(c, "role").?, "host")) .host else .guest, .caps = caps, .pool = &pool, .hooks = .{ .ctx = &ctx, .awaiting = Ctx.isAwaiting, .admitted = Ctx.isAdmitted, .wanted = if (viewer) Ctx.viewerWants else null, .body_cap = Ctx.bodyCap } };
        defer rx.deinit();
        for (try m.streams(a, fx.member(c, "cancelled"))) |s| try rx.forget(s);
        var got = std.json.Array.init(a);
        var err: ?[]const u8 = null;
        for (fx.member(c, "frames").?.array.items) |f| {
            var msg = (rx.push(try m.hex(a, f.string)) catch |e| {
                err = @tagName(frame.closeFor(e));
                break;
            }) orelse continue;
            defer msg.deinit(testing.allocator);
            try got.append(try yielded(a, &msg));
        }
        w.walked += 1;
        if (fx.memberStr(c, "error")) |want| {
            if (err == null or !std.mem.eql(u8, err.?, want)) w.fail("frames receive {s}: {s}, want {s}\n", .{ name, err orelse "no error", want });
            continue;
        }
        if (err) |e| {
            w.fail("frames receive {s}: closed with {s}\n", .{ name, e });
            continue;
        }
        const want = fx.member(c, "expect").?.array.items;
        const unordered = if (fx.member(c, "expectUnordered")) |v| v.bool else false;
        var ok = want.len == got.items.len;
        if (ok) for (want, 0..) |x, i| {
            var hit = m.matches(x, got.items[i], true);
            if (unordered) for (got.items) |g| {
                hit = hit or m.matches(x, g, true);
            };
            ok = ok and hit;
        };
        if (!ok) w.fail("frames receive {s}: messages differ\n", .{name});
    }
    try w.report("pair frames receive");
}

fn anyStream(_: ?*anyopaque, _: u32) bool {
    return true;
}

/// One message to a fresh receiver: whether it was refused; what it yields is freed.
fn refused(role: reassembler.Role, bytes: []const u8) !bool {
    var rx = reassembler.Reassembler{ .gpa = testing.allocator, .role = role, .hooks = .{ .awaiting = anyStream } };
    defer rx.deinit();
    var msg = (rx.push(bytes) catch |e| return if (e == error.OutOfMemory) e else true) orelse return false;
    msg.deinit(testing.allocator);
    return false;
}

/// Every length short of `bytes` refused, and every byte changed three ways fed for what it yields.
fn sweep(w: *fx.Walk, name: []const u8, bytes: []u8) !void {
    for ([_]reassembler.Role{ .host, .guest }) |role| {
        for (0..bytes.len) |n| if (!try refused(role, bytes[0..n])) w.fail("frames sweep {s}: {d} of {d} bytes taken\n", .{ name, n, bytes.len });
        // A changed byte may still be a frame: what matters is a close code or a message, nothing leaked.
        for (bytes) |*b| for ([_]u8{ 0x01, 0x80, 0xff }) |flip| {
            b.* ^= flip;
            _ = try refused(role, bytes);
            b.* ^= flip;
        };
    }
    w.walked += 1;
}

test "pair wire sweep: a frame cut at any length is refused, and one with any byte changed ends cleanly" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/frames.json");
    for (fx.member(doc, "encode").?.array.items) |c|
        try sweep(&w, fx.memberStr(c, "name").?, try a.dupe(u8, try m.hex(a, fx.memberStr(c, "hex").?)));
    for (fx.member(doc, "receive").?.array.items) |c| for (fx.member(c, "frames").?.array.items) |f| {
        const bytes = try a.dupe(u8, try m.hex(a, f.string));
        if (bytes.len <= 256) try sweep(&w, fx.memberStr(c, "name").?, bytes);
    };
    try w.report("pair frames sweep");
}
