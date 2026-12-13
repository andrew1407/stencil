//! What came back from a 2xx provider response (§6 response shapes), including the
//! stencil-server stopReason contract: a truncation or refusal is a console error, never
//! a plan.
const std = @import("std");
const config = @import("../config.zig");
const transport = @import("../transport.zig");
const json = @import("json.zig");
const anthropic = @import("anthropic.zig");
const replyImages = @import("replyImages.zig");

const Provider = config.Provider;
const ClipBuf = transport.ClipBuf;
const clip = transport.clip;
const member = json.member;
const memberStr = json.memberStr;

pub const Extracted = union(enum) {
    text: []u8, // the raw reply text (owned) — feed to parsePlan
    truncated, // stopReason "max_tokens", done_reason / finish_reason "length"
    refusal: []u8, // stopReason "refusal", finish_reason "content_filter"; the refusal text (owned, may be empty)
    bad_reply: []u8, // not in the documented shape; a clipped detail (owned)

    pub fn deinit(self: Extracted, gpa: std.mem.Allocator) void {
        switch (self) {
            .text, .refusal, .bad_reply => |s| if (s.len != 0) gpa.free(s),
            .truncated => {},
        }
    }
};

pub fn extractReply(gpa: std.mem.Allocator, provider: Provider, body: []const u8) error{OutOfMemory}!Extracted {
    return extractReplyWith(gpa, provider, body, null);
}

/// `extractReply`, and the reply's §6.6 pictures into `pictures` (owned) on a `.text` outcome.
pub fn extractReplyWith(gpa: std.mem.Allocator, provider: Provider, body: []const u8, pictures: ?*replyImages.Pictures) error{OutOfMemory}!Extracted {
    var parsed = std.json.parseFromSlice(std.json.Value, gpa, body, .{}) catch
        return badReply(gpa, body);
    defer parsed.deinit();
    const root = parsed.value;
    if (root != .object) return badReply(gpa, body);
    var got: replyImages.Pictures = .{};
    defer got.deinit(gpa);
    try replyImages.collect(gpa, provider, root, &got);
    const out = try extractFrom(gpa, provider, root, body, got.images.items.len != 0);
    if (out == .text) if (pictures) |p| {
        p.* = got;
        got = .{};
    };
    return out;
}

fn extractFrom(gpa: std.mem.Allocator, provider: Provider, root: std.json.Value, body: []const u8, pictured: bool) error{OutOfMemory}!Extracted {
    switch (provider) {
        // Reply text = `message.content`; `done_reason: "length"` is a truncation, never a reply.
        .ollama => {
            if (std.mem.eql(u8, memberStr(root, "done_reason") orelse "", "length")) return .truncated;
            if (member(root, "message")) |m| {
                if (memberStr(m, "content")) |c| return .{ .text = try gpa.dupe(u8, c) };
            }
            return badReply(gpa, body);
        },
        // Reply text = `choices[0].message.content`: a string, its text parts joined, or (§6.6)
        // blank when it is null and the reply kept a picture.
        .openai_compat => {
            const m = replyImages.firstMessage(root) orelse return badReply(gpa, body);
            const finish = finishReason(root);
            // finish_reason `length` is a truncation, `content_filter` a refusal with its text.
            if (std.mem.eql(u8, finish, "length")) return .truncated;
            if (std.mem.eql(u8, finish, "content_filter")) return .{ .refusal = try contentText(gpa, member(m, "content")) };
            const c = member(m, "content") orelse return badReply(gpa, body);
            switch (c) {
                .string => |t| return .{ .text = try gpa.dupe(u8, t) },
                .array => |parts| return .{ .text = try textParts(gpa, parts.items) },
                .null => if (pictured) return .{ .text = try gpa.dupe(u8, "") },
                else => {},
            }
            return badReply(gpa, body);
        },
        // §6.5 Messages: the `text` blocks joined; `stop_reason` max_tokens / refusal are typed.
        .anthropic => return switch ((try anthropic.extract(gpa, root)) orelse return badReply(gpa, body)) {
            .text => |t| .{ .text = t },
            .truncated => .truncated,
            .refusal => |t| .{ .refusal = t },
        },
        // protocol.LlmChatResponse: `text` + `stopReason` (max_tokens / refusal are typed).
        .stencil_server => {
            const text = memberStr(root, "text");
            const stop = memberStr(root, "stopReason") orelse "end_turn";
            if (std.mem.eql(u8, stop, "max_tokens")) return .truncated;
            if (std.mem.eql(u8, stop, "refusal")) return .{ .refusal = try gpa.dupe(u8, text orelse "") };
            const t = text orelse return badReply(gpa, body);
            return .{ .text = try gpa.dupe(u8, t) };
        },
    }
}

fn finishReason(root: std.json.Value) []const u8 {
    const ch = member(root, "choices") orelse return "";
    if (ch != .array or ch.array.items.len == 0) return "";
    return memberStr(ch.array.items[0], "finish_reason") orelse "";
}

// openai-compat content as text (a string or its text parts joined), "" for anything else.
fn contentText(gpa: std.mem.Allocator, content: ?std.json.Value) error{OutOfMemory}![]u8 {
    const c = content orelse return gpa.dupe(u8, "");
    return switch (c) {
        .string => |t| gpa.dupe(u8, t),
        .array => |parts| textParts(gpa, parts.items),
        else => gpa.dupe(u8, ""),
    };
}

fn textParts(gpa: std.mem.Allocator, parts: []const std.json.Value) error{OutOfMemory}![]u8 {
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    for (parts) |p| {
        if (!std.mem.eql(u8, memberStr(p, "type") orelse "", "text")) continue;
        try out.appendSlice(gpa, memberStr(p, "text") orelse "");
    }
    return out.toOwnedSlice(gpa);
}

fn badReply(gpa: std.mem.Allocator, body: []const u8) error{OutOfMemory}!Extracted {
    var buf: ClipBuf = undefined;
    return .{ .bad_reply = try gpa.dupe(u8, clip(&buf, body)) };
}
