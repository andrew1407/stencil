// What a host buffers of a guest (contracts/pair/pair-contract.md §4): a viewer's body that could
// change nothing is dropped as it arrives and answered 403 at FIN, an editor's is kept and applied,
// one guest link's unfinished requests hold at most `caps.maxGuestBytes`, and a body nested past
// `caps.maxJsonDepth` is refused before anything parses it. Several guests: intake_caps_test.zig.
const std = @import("std");
const config = @import("../../src/pair/config.zig");
const frame = @import("../../src/pair/wire/frame.zig");
const hostMod = @import("../../src/pair/host/host.zig");
const access = @import("../../src/pair/host/access.zig");
const inboxMod = @import("../../src/pair/run/inbox.zig");
const rig = @import("rig.zig");
const testing = std.testing;

const a = testing.allocator;
const hello = "{\"v\":1,\"name\":\"Guest\",\"clientId\":\"c_1\",\"secret\":\"s3cret\"}";

const Rig = struct {
    threaded: std.Io.Threaded,
    inbox: inboxMod.Inbox = undefined,
    h: *hostMod.Host = undefined,
    g: *hostMod.Guest = undefined,
    token: [64]u8 = undefined,
    token_len: usize = 0,
    next: u32 = 1,
    /// The most the link's unfinished requests held while the last request arrived.
    peak: usize = 0,

    /// A host sharing `p1` and one welcomed guest (a viewer, as `access.default` makes it), its token minted.
    fn start(self: *Rig, max_guest_bytes: ?usize, own: bool) !void {
        self.inbox = .{ .gpa = a, .io = self.threaded.io() };
        self.h = try hostMod.Host.create(a, self.threaded.io(), "Host");
        if (max_guest_bytes) |n| self.h.store.caps.maxGuestBytes = n;
        _ = try self.h.store.share(.{ .id = "p1", .name = "Shared" }, null);
        self.g = (try self.h.addLink(.{ .id = 1, .body = .{ .loopback = 2 }, .inbox = &self.inbox }, if (own) "" else "s3cret", own, 0)).?;
        var buf: [128]u8 = undefined;
        self.g.ep.receive(frame.encodeInto(&buf, .{ .type = .hello, .payload = hello }), 1);
        const minted = try self.ask("POST", "/auth/token", "", "");
        defer a.free(minted.body);
        const doc = try std.json.parseFromSlice(struct { token: []const u8 }, a, minted.body, .{ .ignore_unknown_fields = true });
        defer doc.deinit();
        self.token_len = doc.value.token.len;
        @memcpy(self.token[0..self.token_len], doc.value.token);
    }

    fn stop(self: *Rig) void {
        self.h.destroy();
        self.inbox.deinit();
        self.threaded.deinit();
    }

    /// One request's frames, FIN held back unless `fin`; the stream it opened.
    fn send(self: *Rig, method: []const u8, path: []const u8, query: []const u8, body: []const u8, fin: bool) !u32 {
        const head = try std.fmt.allocPrint(a, "{{\"method\":\"{s}\",\"path\":\"{s}\",\"query\":\"{s}\",\"headers\":{{\"authorization\":\"Bearer {s}\"}}}}", .{ method, path, query, self.token[0..self.token_len] });
        defer a.free(head);
        const bytes = try frame.streamBody(a, head, body);
        defer a.free(bytes);
        const frames = try rig.chunkMessage(a, .request, self.next, bytes, config.chunk_rtc);
        defer rig.freeFrames(a, frames);
        self.peak = 0;
        for (frames, 1..) |f, i| {
            if (i == frames.len and !fin) f[1] = 0;
            self.g.ep.receive(f, 2);
            self.peak = @max(self.peak, self.g.ep.rx.held);
        }
        defer self.next += 2;
        return self.next;
    }

    const Answer = struct { status: u16, body: []u8 };

    /// A whole request and the host's answer to it; the body is the caller's.
    fn ask(self: *Rig, method: []const u8, path: []const u8, query: []const u8, body: []const u8) !Answer {
        const stream = try self.send(method, path, query, body, true);
        var events: std.ArrayList(inboxMod.Event) = .empty;
        defer events.deinit(a);
        self.inbox.drain(&events, 0);
        defer for (events.items) |e| a.free(e.bytes);
        var all: std.ArrayList(u8) = .empty;
        defer all.deinit(a);
        for (events.items) |e| if (e.kind == .message) {
            const f = try frame.decode(e.bytes, .{});
            if (f.type == .response and f.stream == stream) try all.appendSlice(a, f.payload);
        };
        if (all.items.len < 4) return error.NoAnswer;
        const hl = std.mem.readInt(u32, all.items[0..4], .big);
        const doc = try std.json.parseFromSlice(struct { status: u16 }, a, all.items[4..][0..hl], .{ .ignore_unknown_fields = true });
        defer doc.deinit();
        return .{ .status = doc.value.status, .body = try a.dupe(u8, all.items[4 + hl ..]) };
    }
};

test "pair host: a viewer's 1 MiB write buffers no more than its head and is answered 403; an editor's is applied" {
    var r = Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start(null, false);
    defer r.stop();
    const body = try a.alloc(u8, 1 << 20);
    defer a.free(body);
    @memset(body, 7);
    const path = "/projects/p1/files/result";

    const refused = try r.ask("POST", path, "ext=png&w=4&h=3", body);
    defer a.free(refused.body);
    try testing.expectEqual(@as(u16, 403), refused.status);
    try testing.expect(std.mem.indexOf(u8, refused.body, "forbidden") != null);
    try testing.expect(r.peak < 512 and r.peak > 4);
    try testing.expectEqual(@as(usize, 0), r.g.ep.rx.held);
    try testing.expectError(error.noFile, r.h.store.getFile("p1", "result"));

    // What a viewer may send keeps its body: a message to a chat that is not shared is 409, not 403.
    const chat = try r.ask("POST", "/pair/chat", "", "{\"text\":\"hi\"}");
    defer a.free(chat.body);
    try testing.expectEqual(@as(u16, 409), chat.status);

    try testing.expect(access.set(r.h, 1, .edit));
    const applied = try r.ask("POST", path, "ext=png&w=4&h=3", body);
    defer a.free(applied.body);
    try testing.expectEqual(@as(u16, 201), applied.status);
    try testing.expect(r.peak > body.len - config.chunk_rtc);
    try testing.expectEqualSlices(u8, body, (try r.h.store.getFile("p1", "result")).bytes);
}

test "pair host: a body dropped from a viewer is answered 403 though the host made it an editor before its last frame" {
    var r = Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start(null, false);
    defer r.stop();
    const stream = try r.send("POST", "/projects/p1/files/result", "ext=png&w=4&h=3", "pixels", false);
    try testing.expect(access.set(r.h, 1, .edit));
    var buf: [16]u8 = undefined;
    r.g.ep.receive(frame.encodeInto(&buf, .{ .type = .request, .stream = stream }), 3);
    try testing.expect(!r.g.ep.closed);
    try testing.expectError(error.noFile, r.h.store.getFile("p1", "result"));
    try testing.expectEqual(@as(i64, 0), r.h.store.get("p1").?.record.version);
}

test "pair host: a guest link's unfinished requests hold caps.maxGuestBytes together, one byte more is bodyTooLarge" {
    var r = Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start(4096, false);
    defer r.stop();
    try testing.expect(access.set(r.h, 1, .edit));
    var body: [4096]u8 = @splat(1);
    const path = "/projects/p1/files/result";
    _ = try r.send("POST", path, "", body[0..1024], false);
    const first = r.g.ep.rx.held;
    try testing.expect(first > 1024 and !r.g.ep.closed);
    // A second stream fills the budget to the byte: the head is the same length as the first's.
    const room = 4096 - first - (first - 1024);
    const second = try r.send("POST", path, "", body[0..room], false);
    try testing.expectEqual(@as(usize, 4096), r.g.ep.rx.held);
    try testing.expect(!r.g.ep.closed);
    var buf: [16]u8 = undefined;
    r.g.ep.receive(frame.encodeInto(&buf, .{ .type = .request, .stream = second, .fin = false, .payload = "x" }), 3);
    try testing.expect(r.g.ep.closed);
    try testing.expectEqual(config.Close.bodyTooLarge, r.g.ep.close_code);
}

test "pair host: the host's own link is held to no such budget" {
    var r = Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start(64, true);
    defer r.stop();
    var body: [4096]u8 = @splat(1);
    _ = try r.send("POST", "/projects/p1/files/result", "", &body, false);
    try testing.expect(!r.g.ep.closed and r.g.ep.rx.held > body.len);
}

/// A create whose layout nests `n` arrays inside its object: `n + 1` levels deep.
fn nestedCreate(n: usize) ![]u8 {
    const head = "{\"name\":\"N\",\"hasImage\":true,\"layout\":";
    const out = try a.alloc(u8, head.len + 2 * n + 1);
    @memcpy(out[0..head.len], head);
    @memset(out[head.len..][0..n], '[');
    @memset(out[head.len + n ..][0..n], ']');
    out[out.len - 1] = '}';
    return out;
}

test "pair host: a body nested past caps.maxJsonDepth is refused 400 before it is parsed, one at the cap is taken" {
    var r = Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start(null, false);
    defer r.stop();
    try testing.expect(access.set(r.h, 1, .edit));
    const depth = (config.Caps{}).maxJsonDepth;
    for ([_]struct { usize, u16 }{ .{ depth - 1, 201 }, .{ depth, 400 }, .{ 100_000, 400 } }) |c| {
        const body = try nestedCreate(c[0]);
        defer a.free(body);
        for ([_][]const u8{ "POST", "PUT" }, [_][]const u8{ "/projects", "/projects/p1" }) |method, path| {
            const res = try r.ask(method, path, "", body);
            defer a.free(res.body);
            try testing.expectEqual(if (c[1] == 201 and method[1] == 'U') @as(u16, 200) else c[1], res.status);
            if (c[1] == 400) try testing.expect(std.mem.indexOf(u8, res.body, "invalid JSON body") != null);
        }
    }
    try testing.expect(!r.g.ep.closed);
    try testing.expectEqual(@as(usize, 2), r.h.store.entries.count());
}
