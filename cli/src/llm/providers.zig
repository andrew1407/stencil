//! The embedded `common/config/llm/providers.json` (llm-contract §5–§6): each provider's
//! default base URL, and the anthropic wire's chat path, API version, default model and token
//! cap, and how long its session key is held. Parsed once on first use; every string slices
//! into the embedded asset, so it is static.
const std = @import("std");

const asset = @embedFile("providers.json");

pub const Defaults = struct {
    ollama_url: []const u8,
    openai_url: []const u8,
    anthropic_url: []const u8,
    anthropic_chat_path: []const u8,
    ollama_chat_path: []const u8,
    openai_chat_path: []const u8,
    server_chat_path: []const u8,
    anthropic_version: []const u8, // anthropicUpstream.version: the `anthropic-version` header
    default_model: []const u8, // serverDefaults.model: an empty model means this one
    max_tokens: u32, // serverDefaults.maxTokens: the body's `max_tokens`
    key_ttl_minutes: u32, // providers.anthropic.sessionKey.ttlMinutes
    reply_images: ReplyImages,
};

/// replyImages (llm-providers.md §6.6): what one reply's pictures and clips may be.
pub const ReplyImages = struct {
    maxCount: usize,
    maxBytes: usize,
    maxClipBytes: usize,
    maxSide: u32,
    maxPixels: u64,
    mediaTypes: []const []const u8,
    clipTypes: []const []const u8,
    mp4Brands: []const []const u8,
};

/// timeouts.perSurface.cli.chatSeconds: how long one console LLM call may run. Read at comptime,
/// since transport.zig's deadline is a constant.
pub const cli_chat_seconds: u32 = blk: {
    @setEvalBranchQuota(asset.len * 4);
    const surfaces = asset[std.mem.indexOf(u8, asset, "\"perSurface\"").?..];
    const cli = surfaces[std.mem.indexOf(u8, surfaces, "\"cli\"").?..];
    const needle = "\"chatSeconds\": ";
    const at = std.mem.indexOf(u8, cli, needle).? + needle.len;
    var end = at;
    while (std.ascii.isDigit(cli[end])) end += 1;
    break :blk std.fmt.parseInt(u32, cli[at..end], 10) catch @compileError("providers.json: bad cli chatSeconds");
};

/// reply.maxBytes: a provider reply's text cap.
pub const reply_max_bytes: usize = comptimeNumber("\"reply\": {", "\"maxBytes\": ");

/// The most one provider reply buffers (§6.6): reply.maxBytes plus one maxClipBytes clip as base64.
pub const reply_read_cap: usize = reply_max_bytes + 4 * (std.math.divCeil(usize, comptimeNumber("\"replyImages\": {", "\"maxClipBytes\": "), 3) catch unreachable);

fn comptimeNumber(comptime section: []const u8, comptime needle: []const u8) usize {
    @setEvalBranchQuota(asset.len * 4);
    const from = asset[std.mem.indexOf(u8, asset, section).?..];
    const at = std.mem.indexOf(u8, from, needle).? + needle.len;
    var end = at;
    while (std.ascii.isDigit(from[end])) end += 1;
    return std.fmt.parseInt(usize, from[at..end], 10) catch @compileError("providers.json: bad " ++ needle);
}

var cached: ?Defaults = null;
var scratch: [4096]u8 = undefined;

/// The parsed defaults. The first call parses: `buildRequest` makes it on the calling thread
/// before any worker reads a value.
pub fn get() *const Defaults {
    if (cached == null) cached = parse();
    return &cached.?;
}

/// The anthropic session key's lifetime in ms.
/// A decoded reply picture past the caps: a side over `maxSide`, or over `maxPixels` in all (§6.6).
pub fn pastReplyImageSize(width: u32, height: u32) bool {
    const caps = get().reply_images;
    return width > caps.maxSide or height > caps.maxSide or @as(u64, width) * height > caps.maxPixels;
}

pub fn keyTtlMs() i64 {
    return @as(i64, get().key_ttl_minutes) * std.time.ms_per_min;
}

fn parse() Defaults {
    const Doc = struct {
        providers: struct {
            ollama: struct { defaultBaseUrl: []const u8, chatPath: []const u8 },
            @"openai-compat": struct { defaultBaseUrl: []const u8, chatPath: []const u8 },
            anthropic: struct {
                defaultBaseUrl: []const u8,
                chatPath: []const u8,
                sessionKey: struct { ttlMinutes: u32 },
            },
            @"stencil-server": struct { chatPath: []const u8 },
        },
        anthropicUpstream: struct { version: []const u8 },
        serverDefaults: struct { model: []const u8, maxTokens: u32 },
        replyImages: ReplyImages,
    };
    var fba = std.heap.FixedBufferAllocator.init(&scratch);
    const doc = std.json.parseFromSliceLeaky(Doc, fba.allocator(), asset, .{
        .ignore_unknown_fields = true,
    }) catch @panic("embedded providers.json is malformed");
    const p = doc.providers;
    const d = Defaults{
        .ollama_url = p.ollama.defaultBaseUrl,
        .openai_url = p.@"openai-compat".defaultBaseUrl,
        .anthropic_url = p.anthropic.defaultBaseUrl,
        .anthropic_chat_path = p.anthropic.chatPath,
        .ollama_chat_path = p.ollama.chatPath,
        .openai_chat_path = p.@"openai-compat".chatPath,
        .server_chat_path = p.@"stencil-server".chatPath,
        .anthropic_version = doc.anthropicUpstream.version,
        .default_model = doc.serverDefaults.model,
        .max_tokens = doc.serverDefaults.maxTokens,
        .key_ttl_minutes = p.anthropic.sessionKey.ttlMinutes,
        .reply_images = doc.replyImages,
    };
    inline for (.{ d.ollama_url, d.openai_url, d.anthropic_url, d.anthropic_chat_path, d.ollama_chat_path, d.openai_chat_path, d.server_chat_path, d.anthropic_version, d.default_model }) |s| {
        if (s.len == 0) @panic("embedded providers.json: an empty default");
    }
    if (d.reply_images.maxCount == 0 or d.reply_images.maxSide == 0 or d.reply_images.maxClipBytes == 0 or d.reply_images.maxPixels == 0) @panic("embedded providers.json: a zero replyImages cap");
    if (d.max_tokens == 0 or d.key_ttl_minutes == 0) @panic("embedded providers.json: a zero default");
    return d;
}

const testing = std.testing;

test "providers.json: the anthropic entry, its upstream constants and the session-key TTL" {
    const d = get();
    try testing.expectEqualStrings("https://api.anthropic.com", d.anthropic_url);
    try testing.expectEqualStrings("/v1/messages", d.anthropic_chat_path);
    try testing.expectEqualStrings("/api/chat", d.ollama_chat_path);
    try testing.expectEqualStrings("/chat/completions", d.openai_chat_path);
    try testing.expectEqualStrings("/llm/chat", d.server_chat_path);
    try testing.expectEqualStrings("2023-06-01", d.anthropic_version);
    try testing.expect(d.default_model.len != 0 and d.max_tokens > 0);
    try testing.expectEqual(@as(i64, 720 * 60 * 1000), keyTtlMs());
}

test "the comptime cli chatSeconds is what a real parse of providers.json reads" {
    const parsed = try std.json.parseFromSlice(std.json.Value, testing.allocator, asset, .{});
    defer parsed.deinit();
    const cli = parsed.value.object.get("timeouts").?.object.get("perSurface").?.object.get("cli").?.object;
    try testing.expectEqual(@as(i64, cli_chat_seconds), cli.get("chatSeconds").?.integer);
}

test "the reply read cap is reply.maxBytes plus one maxClipBytes clip as base64" {
    const parsed = try std.json.parseFromSlice(std.json.Value, testing.allocator, asset, .{});
    defer parsed.deinit();
    const root = parsed.value.object;
    const text: usize = @intCast(root.get("reply").?.object.get("maxBytes").?.integer);
    const clip: usize = @intCast(root.get("replyImages").?.object.get("maxClipBytes").?.integer);
    try testing.expectEqual(text, reply_max_bytes);
    try testing.expectEqual(text + 4 * ((clip + 2) / 3), reply_read_cap);
    try testing.expectEqual(clip, get().reply_images.maxClipBytes);
}

test "a reply picture is past its caps over maxSide on a side or over maxPixels in all" {
    const caps = get().reply_images;
    try std.testing.expect(!pastReplyImageSize(caps.maxSide, @intCast(caps.maxPixels / caps.maxSide)));
    try std.testing.expect(pastReplyImageSize(caps.maxSide, @intCast(caps.maxPixels / caps.maxSide + 1)));
    try std.testing.expect(pastReplyImageSize(caps.maxSide + 1, 1) and pastReplyImageSize(1, caps.maxSide + 1));
}
