// Walks common/fixtures/pair/routes.json (contracts/pair/pair-contract.md §6, §6a) against the
// cli's responder: each case on a fresh store holding the seed, one minted token, every step's
// status, headers, body and the exact events it announced to the guest.
const std = @import("std");
const storeMod = @import("../../src/pair/host/store.zig");
const record = @import("../../src/pair/host/record.zig");
const responder = @import("../../src/pair/host/responder.zig");
const chatMod = @import("../../src/pair/host/chat.zig");
const config = @import("../../src/pair/config.zig");
const fx = @import("../fixture_corpus.zig");
const m = @import("match.zig");
const testing = std.testing;

const seed_fields = .{ "id", "name", "createdAt", "updatedAt", "version", "hasImage", "imageW", "imageH", "originalHash", "color", "description", "keywords", "blankColor" };

const Heard = struct {
    a: std.mem.Allocator,
    events: std.ArrayList([]const u8) = .empty,
    fn take(ctx: ?*anyopaque, json: []const u8) void {
        const self: *Heard = @ptrCast(@alignCast(ctx.?));
        self.events.append(self.a, self.a.dupe(u8, json) catch return) catch {};
    }
};

/// The case's own `seed` when it has one, else the corpus's.
fn seed(a: std.mem.Allocator, s: *storeMod.Store, doc: std.json.Value, case: std.json.Value) !void {
    for ((fx.member(case, "seed") orelse fx.member(doc, "seed").?).array.items) |entry| {
        // A project the host holds but never shared: this host has no local side to put it in.
        if (fx.member(entry, "shared")) |shared| if (!shared.bool) continue;
        var r: record.Record = .{};
        try record.apply(a, &r, fx.member(entry, "record").?.object, seed_fields);
        const layout = fx.member(entry, "layout").?;
        const text: ?[]const u8 = if (layout == .null) null else try std.json.Stringify.valueAlloc(a, layout, .{});
        const e = try s.share(r, text);
        var it = fx.member(entry, "files").?.object.iterator();
        while (it.next()) |f| {
            const bytes = try s.gpa.dupe(u8, try m.hex(a, fx.memberStr(f.value_ptr.*, "bodyHex").?));
            try s.setFile(e, f.key_ptr.*, bytes, fx.memberStr(f.value_ptr.*, "ext").?);
        }
    }
}

fn bodyOf(a: std.mem.Allocator, req: std.json.Value) ![]const u8 {
    if (fx.member(req, "json")) |j| return std.json.Stringify.valueAlloc(a, j, .{});
    if (fx.memberStr(req, "bodyHex")) |h| return m.hex(a, h);
    return "";
}

fn checkStep(w: *fx.Walk, name: []const u8, res: responder.Response, expect: std.json.Value) !void {
    const a = w.alloc();
    if (res.status != @as(u16, @intCast(fx.member(expect, "status").?.integer))) return w.fail("routes {s}: status {d}\n", .{ name, res.status });
    if (fx.member(expect, "headers")) |hs| {
        var it = hs.object.iterator();
        while (it.next()) |h| {
            const key = h.key_ptr.*;
            const got = if (std.mem.eql(u8, key, "etag")) res.etag() else if (std.mem.eql(u8, key, "x-content-type-options")) (if (res.nosniff) "nosniff" else "") else res.content_type;
            if (!std.mem.eql(u8, got, h.value_ptr.string)) w.fail("routes {s}: header {s} is '{s}'\n", .{ name, h.key_ptr.*, got });
        }
    }
    if (fx.memberStr(expect, "bodyHex")) |h| if (!std.mem.eql(u8, res.body, try m.hex(a, h))) w.fail("routes {s}: body differs\n", .{name});
    if (fx.member(expect, "json")) |want| {
        const got = std.json.parseFromSliceLeaky(std.json.Value, a, res.body, .{}) catch return w.fail("routes {s}: body is not JSON\n", .{name});
        if (!m.matches(want, got, false)) w.fail("routes {s}: json differs: {s}\n", .{ name, res.body });
    }
}

fn accessOf(word: ?[]const u8) config.Access {
    return std.meta.stringToEnum(config.Access, word orelse "edit") orelse .edit;
}

test "pair routes corpus: every step answers as the server would, with its events" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const doc = try fx.loadJson(a, w.io(), "pair/routes.json");
    for (fx.member(doc, "cases").?.array.items) |c| {
        const name = fx.memberStr(c, "name").?;
        var heard = Heard{ .a = a };
        var s = storeMod.Store{ .gpa = testing.allocator, .io = w.io(), .caps = m.capsOf(fx.member(c, "caps")), .announce = .{ .ctx = &heard, .func = Heard.take } };
        defer s.deinit();
        try seed(a, &s, doc, c);
        var tokens: responder.Tokens = .{};
        // §6c: the walker's chat takes every message and answers none, under the case's own caps; it holds no pictures.
        var chat = chatMod.Chat{ .gpa = testing.allocator, .io = w.io(), .caps = s.caps };
        defer chat.deinit();
        // §6b: the case's access is its guest's, `edit` when absent; an `access` step changes it.
        var guest = responder.Guest{ .tokens = &tokens, .access = accessOf(fx.memberStr(c, "access")), .chat = &chat, .name = "Guest" };
        const bearer = try a.print("Bearer {s}", .{tokens.mint(w.io())});
        for (fx.member(c, "steps").?.array.items) |step| {
            heard.events.clearRetainingCapacity();
            w.walked += 1;
            if (fx.memberStr(step, "unshare")) |id| {
                if (!s.unshare(id)) w.fail("routes {s}: unshare {s} failed\n", .{ name, id });
            } else if (fx.memberStr(step, "access")) |word| {
                guest.access = accessOf(word);
            } else if (fx.member(step, "chat")) |on| {
                chat.setOn(on.bool);
            } else {
                const req = fx.member(step, "request").?;
                const auth = fx.memberStr(req, "auth") orelse "token";
                const hs = fx.member(req, "headers");
                const res = try responder.respond(testing.allocator, &s, guest, .{
                    .method = fx.memberStr(req, "method").?,
                    .path = fx.memberStr(req, "path").?,
                    .query = fx.memberStr(req, "query") orelse "",
                    .authorization = if (std.mem.eql(u8, auth, "token")) bearer else if (std.mem.eql(u8, auth, "wrong")) "Bearer pt_wrong" else "",
                    .if_none_match = if (hs) |h| fx.memberStr(h, "if-none-match") orelse "" else "",
                    .body = try bodyOf(a, req),
                });
                defer res.deinit(testing.allocator);
                try checkStep(&w, name, res, fx.member(step, "expect").?);
            }
            const want = fx.member(step, "events") orelse continue;
            var got = std.json.Array.init(a);
            for (heard.events.items) |e| try got.append(try std.json.parseFromSliceLeaky(std.json.Value, a, e, .{}));
            if (!m.matches(want, .{ .array = got }, false)) w.fail("routes {s}: events differ ({d} sent)\n", .{ name, got.items.len });
        }
    }
    try w.report("pair routes");
}
