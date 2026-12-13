// Walks the shared reply-pictures corpus (common/fixtures/llm/replyImages/, llm-providers.md §6.6)
// through the cli's reply extraction: each case's 2xx response gives its text (or its error kind),
// the kept pictures in reply order as `{ mediaType, data }`, and the dropped count.
const std = @import("std");
const llm = @import("../../src/llm.zig");
const fx = @import("../fixture_corpus.zig");
const testing = std.testing;

fn providerOf(s: []const u8) llm.Provider {
    if (std.mem.eql(u8, s, "ollama")) return .ollama;
    if (std.mem.eql(u8, s, "openai")) return .openai_compat;
    if (std.mem.eql(u8, s, "anthropic")) return .anthropic;
    return .stencil_server;
}

fn imagesMatch(want: ?std.json.Value, got: []const llm.ReplyImage) bool {
    const items: []const std.json.Value = if (want) |w| w.array.items else &.{};
    if (items.len != got.len) return false;
    for (items, got) |w, g| {
        if (!std.mem.eql(u8, fx.memberStr(w, "mediaType").?, g.media_type)) return false;
        if (!std.mem.eql(u8, fx.memberStr(w, "data").?, g.data)) return false;
    }
    return true;
}

/// `payloads`: each placeholder string in `response` and `expectImages` becomes the base64 of
/// `bytes` bytes, the head's decoded bytes first and zeros after.
fn withPayloads(a: std.mem.Allocator, case: std.json.Value) !void {
    const payloads = fx.member(case, "payloads") orelse return;
    var it = payloads.object.iterator();
    while (it.next()) |p| {
        const head_b64 = fx.memberStr(p.value_ptr.*, "head").?;
        const raw = try a.alloc(u8, @intCast(fx.member(p.value_ptr.*, "bytes").?.integer));
        @memset(raw, 0);
        const head_len = try std.base64.standard.Decoder.calcSizeForSlice(head_b64);
        try std.base64.standard.Decoder.decode(raw[0..head_len], head_b64);
        const text = try a.alloc(u8, std.base64.standard.Encoder.calcSize(raw.len));
        _ = std.base64.standard.Encoder.encode(text, raw);
        put(case.object.getPtr("response"), p.key_ptr.*, text);
        put(case.object.getPtr("expectImages"), p.key_ptr.*, text);
    }
}

fn put(v: ?*std.json.Value, placeholder: []const u8, text: []const u8) void {
    const at = v orelse return;
    switch (at.*) {
        .string => |s| if (std.mem.eql(u8, s, placeholder)) {
            at.* = .{ .string = text };
        },
        .array => |*arr| for (arr.items) |*item| put(item, placeholder, text),
        .object => |*obj| {
            var it = obj.iterator();
            while (it.next()) |e| put(e.value_ptr, placeholder, text);
        },
        else => {},
    }
}

test "replyImages corpus: the kept pictures and the dropped count on every wire" {
    var w = fx.Walk.start();
    defer w.stop();
    const a = w.alloc();
    const g = testing.allocator; // the code under test: its leaks fail the walk

    for (try w.cases("llm/replyImages/cases.json")) |case| {
        w.walked += 1;
        try withPayloads(a, case);
        const name = fx.memberStr(case, "name").?;
        const provider = providerOf(fx.memberStr(case, "provider").?);
        const body = try fx.stringify(a, fx.member(case, "response").?);
        var pics: llm.ReplyPictures = .{};
        defer pics.deinit(g);
        const ex = try llm.extractReplyWith(g, provider, body, &pics);
        defer ex.deinit(g);

        if (fx.memberStr(case, "expectReply")) |want| {
            if (ex != .text or !std.mem.eql(u8, ex.text, want))
                w.fail("replyImages '{s}': want text \"{s}\", got {s}\n", .{ name, want, @tagName(ex) });
        } else {
            const kind = fx.memberStr(fx.member(case, "expectError").?, "kind").?;
            if (!std.mem.eql(u8, kind, "badReply") or ex != .bad_reply)
                w.fail("replyImages '{s}': want {s}, got {s}\n", .{ name, kind, @tagName(ex) });
            continue;
        }
        if (!imagesMatch(fx.member(case, "expectImages"), pics.images.items))
            w.fail("replyImages '{s}': kept {d} picture(s), not the expected ones\n", .{ name, pics.images.items.len });
        const dropped: usize = if (fx.member(case, "expectDropped")) |d| @intCast(d.integer) else 0;
        if (dropped != pics.dropped)
            w.fail("replyImages '{s}': dropped {d}, want {d}\n", .{ name, pics.dropped, dropped });
    }
    try testing.expect(w.walked >= 10);
    try w.report("replyImages");
}

test "replyImages: a kept picture decodes to its bytes, and a text-only caller gets none" {
    const g = testing.allocator;
    const png = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==";
    const body = "{\"text\":\"t\",\"images\":[{\"mediaType\":\"image/png\",\"data\":\"" ++ png ++ "\"}]}";
    var pics: llm.ReplyPictures = .{};
    defer pics.deinit(g);
    const ex = try llm.extractReplyWith(g, .stencil_server, body, &pics);
    defer ex.deinit(g);
    try testing.expectEqual(@as(usize, 1), pics.images.items.len);
    const bytes = try llm.decodeReplyImage(g, pics.images.items[0].data);
    defer g.free(bytes);
    var want: [png.len]u8 = undefined;
    const n = try std.base64.standard.Decoder.calcSizeForSlice(png);
    try std.base64.standard.Decoder.decode(want[0..n], png);
    try testing.expectEqualSlices(u8, want[0..n], bytes);

    const plain = try llm.extractReply(g, .stencil_server, body);
    defer plain.deinit(g);
    try testing.expectEqualStrings("t", plain.text);
}

test "replyImages: a truncated pictured reply is the typed error and keeps no picture" {
    const g = testing.allocator;
    const body = "{\"text\":\"t\",\"stopReason\":\"max_tokens\",\"images\":[{\"mediaType\":\"image/jpeg\",\"data\":\"/9j/4AAQSkZJRgABAQAAAQAB\"}]}";
    var pics: llm.ReplyPictures = .{};
    defer pics.deinit(g);
    const ex = try llm.extractReplyWith(g, .stencil_server, body, &pics);
    defer ex.deinit(g);
    try testing.expect(ex == .truncated);
    try testing.expectEqual(@as(usize, 0), pics.images.items.len);
}
