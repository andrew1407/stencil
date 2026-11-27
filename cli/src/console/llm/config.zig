//! `/llm` — the console's provider configuration (contract §5) and the context suffix the
//! assistant sees: which servers this session connected to, and the active project.
const std = @import("std");
const pairChat = @import("../handlers/pair/chat.zig");
const pair = @import("../../pair/pair.zig");
const server = @import("../../server/client.zig");
const logo = @import("../../app/logo.zig");
const llm = @import("../../llm.zig");
const Session = @import("../session.zig").Session;
const key = @import("key.zig");

// The wire/parse half lives in llm.zig (the CLI's port of llm-contract.md); this is the executor
// half — validated actions run through the SAME session operations the console commands use.

/// `/llm [provider|url|model|key|server <value>]` — show or override the session's LLM config,
/// seeded from `STENCIL_LLM_*`. A provider change re-fills its default baseUrl unless '/llm url' did.
pub fn doLlm(session: *Session, io: std.Io, arg: []const u8) !void {
    if (pairChat.llmLocked(session, arg)) return;
    const cfg = try session.llmConfig(io);
    key.dropExpired(session, io, cfg);
    switch (llm.parseCmd(arg)) {
        .show => showLlm(session, cfg),
        .usage => logo.print("usage: /llm [provider <ollama|openai-compat|anthropic|stencil-server> | url <baseUrl> | model <name> | key [<apiKey>|forget] | server <serverUrl>]\n", .{}),
        .bad_provider => |t| logo.err("unknown LLM provider '{s}' — ollama, openai-compat, anthropic, or stencil-server\n", .{t}),
        .provider => |p| {
            const had_key = cfg.api_key.len != 0;
            try cfg.setProvider(session.gpa, p);
            if (p == .stencil_server) {
                logo.print("llm provider set to {s}\n", .{p.label()});
            } else {
                logo.print("llm provider set to {s} (url {s})\n", .{ p.label(), cfg.base_url });
            }
            if (had_key and cfg.api_key.len == 0) logo.note("the API key was dropped — a key never follows a switch to or from anthropic\n", .{});
            if (p == .anthropic and cfg.api_key.len == 0) logo.print("'/llm key' enters your Anthropic API key — the input is hidden, and it is held for this console only\n", .{});
        },
        .url => |u| {
            try cfg.setBaseUrl(session.gpa, u);
            logo.print("llm url set to {s}\n", .{cfg.base_url});
        },
        .model => |m| {
            try cfg.setModel(session.gpa, m);
            logo.print("llm model set to {s}\n", .{cfg.model});
        },
        .key => |k| try key.setKey(session, io, cfg, k),
        .key_prompt => {
            _ = try key.promptKey(session, io, cfg);
        },
        .key_forget => key.forget(session, cfg),
        .server => |s| {
            try cfg.setServerUrl(session.gpa, s);
            logo.print("llm server set to {s}\n", .{cfg.server_url});
        },
    }
}

/// The bare `/llm` listing: every setting on its own row, secrets masked, plus where the
/// stencil-server auth would come from.
fn showLlm(session: *Session, cfg: *const llm.Config) void {
    logo.print("llm: provider {s} — '/llm provider|url|model|key|server <value>' to change (env: STENCIL_LLM_*)\n", .{cfg.provider.label()});
    logo.print("  url:    {s}\n", .{if (cfg.base_url.len != 0) cfg.base_url else "(none)"});
    const default_model = if (cfg.provider == .anthropic) llm.providerDefaults().default_model else "(provider default)";
    logo.print("  model:  {s}\n", .{if (cfg.model.len != 0) cfg.model else default_model});
    var kbuf: [64]u8 = undefined;
    logo.print("  key:    {s}\n", .{key.status(cfg, &kbuf)});
    if (cfg.server_url.len != 0) {
        logo.print("  server: {s}\n", .{cfg.server_url});
    } else if (firstServer(session)) |c| {
        logo.print("  server: (unset — would use the connected {s})\n", .{c.base});
    } else {
        logo.print("  server: (not set)\n", .{});
    }
    logo.print("  token:  {s}\n", .{if (cfg.server_token.len != 0) "(set, hidden)" else "(not set — reuses a matching /connect token)"});
}

/// The resolved stencil-server endpoint + bearer for one turn, both owned by the caller: a plan's
/// disconnect, reconnect or re-mint frees the connection's token before a continuation round.
pub const ServerAuth = struct {
    url: []u8,
    token: []u8,

    pub fn deinit(self: ServerAuth, gpa: std.mem.Allocator) void {
        gpa.free(self.url);
        gpa.free(self.token);
    }
};

/// Contract §5 (cli row): when /connect-ed to the configured serverUrl (or, when empty, the first
/// connection) reuse the live session token; else fall back to STENCIL_LLM_SERVER_TOKEN.
pub fn resolveServerAuth(session: *Session, cfg: *const llm.Config) !?ServerAuth {
    const gpa = session.gpa;
    if (cfg.server_url.len == 0) {
        if (firstServer(session)) |c| return try owned(gpa, try gpa.dupe(u8, c.base), c.token);
        logo.err("the stencil-server provider needs a server — '/connect <url>' first, or '/llm server <url>' / STENCIL_LLM_SERVER_URL\n", .{});
        return null;
    }
    const base = try server.normalizeBase(gpa, cfg.server_url);
    return try owned(gpa, base, if (session.findServer(base)) |c| c.token else cfg.server_token);
}

/// The first connection the assistant may use: never a paired host (contracts/pair §7).
fn firstServer(session: *Session) ?*server.Client {
    for (session.servers.items) |*c| if (!pair.isPairAddress(c.base)) return c;
    return null;
}

fn owned(gpa: std.mem.Allocator, url: []u8, token: []const u8) !ServerAuth {
    errdefer gpa.free(url);
    return .{ .url = url, .token = try gpa.dupe(u8, token) };
}

/// Build the console-context system-prompt suffix over `arena` (caller frees): one llm.ConsoleServer
/// per live connection. Tokens have no field to ride in; only the base URL ever leaves here.
pub fn consoleContext(session: *Session, arena: std.mem.Allocator, with_projects: bool) error{OutOfMemory}![]u8 {
    var servers: std.ArrayList(llm.ConsoleServer) = .empty;
    for (session.servers.items) |*c| {
        if (pair.isPairAddress(c.base)) continue; // a paired host is never offered to the assistant (§7)
        try servers.append(arena, .{
            .url = c.base,
            .active = session.remote_url != null and std.mem.eql(u8, session.remote_url.?, c.base),
            .projects = if (with_projects) try projectNames(c, arena) else null,
        });
    }
    const active: []const u8 = if (session.hasRemote()) (session.label orelse "") else "";
    return llm.consoleContextAlloc(arena, servers.items, active);
}

/// A paired guest's turn (§6c, §9): no saved server, server URL or project of the host's but the shared
/// project when the editor shows it, so nothing the assistant says can name one to the guests.
pub fn guestContext(session: *Session, arena: std.mem.Allocator) error{OutOfMemory}![]u8 {
    const url = session.remote_url orelse "";
    const shared = session.hasRemote() and url.len != 0 and std.mem.eql(u8, url, session.pair.address());
    return llm.consoleContextAlloc(arena, &.{}, if (shared) session.label orelse "" else "");
}

/// One server's project names (arena-owned), or null when the listing fails — the
/// context then omits that server's line rather than claiming it holds nothing.
fn projectNames(c: *server.Client, arena: std.mem.Allocator) error{OutOfMemory}!?[]const []const u8 {
    const infos = c.listProjectInfos() catch return null;
    defer server.freeProjectList(c.gpa, infos);
    const names = try arena.alloc([]const u8, infos.len);
    for (infos, 0..) |p, i| names[i] = try arena.dupe(u8, p.name);
    return names;
}

const testing = std.testing;

test "resolveServerAuth hands back its own token, which outlives the connection it came from" {
    const a = testing.allocator;
    var session: Session = .{ .gpa = a };
    defer session.deinit();
    try session.servers.append(a, .{
        .gpa = a,
        .io = undefined,
        .base = try a.dupe(u8, "http://s"),
        .token = try a.dupe(u8, "live"),
        .auth = try a.dupe(u8, "Bearer live"),
        .credential = try a.dupe(u8, ""),
    });
    var cfg: llm.Config = .{ .provider = .stencil_server };
    const auth = (try resolveServerAuth(&session, &cfg)).?;
    defer auth.deinit(a);
    var gone = session.servers.pop().?;
    gone.deinit();
    try testing.expectEqualStrings("http://s", auth.url);
    try testing.expectEqualStrings("live", auth.token);
}

test "a guest's turn names no server of the host's, and the shared project only while the editor shows it" {
    const a = testing.allocator;
    var session: Session = .{ .gpa = a };
    defer session.deinit();
    try session.servers.append(a, .{ .gpa = a, .io = undefined, .base = try a.dupe(u8, "http://studio.lan:8080"), .token = try a.dupe(u8, "t"), .auth = try a.dupe(u8, "Bearer t"), .credential = try a.dupe(u8, "") });
    const pair_url = "https://abcd1234.pair.invalid";
    @memcpy(session.pair.address_buf[0..pair_url.len], pair_url);
    session.pair.address_len = pair_url.len;
    session.label = try a.dupe(u8, "Shared board");
    session.remote_id = try a.dupe(u8, "p1");
    session.remote_url = try a.dupe(u8, pair_url);
    var arena = std.heap.ArenaAllocator.init(a);
    defer arena.deinit();
    const shown = try guestContext(&session, arena.allocator());
    try testing.expect(std.mem.indexOf(u8, shown, "\"Shared board\"") != null);
    try testing.expect(std.mem.indexOf(u8, shown, "studio.lan") == null);
    a.free(session.remote_url.?);
    session.remote_url = try a.dupe(u8, "http://studio.lan:8080");
    const other = try guestContext(&session, arena.allocator());
    try testing.expect(std.mem.indexOf(u8, other, "studio.lan") == null and std.mem.indexOf(u8, other, "Shared board") == null);
    try testing.expect(std.mem.indexOf(u8, try consoleContext(&session, arena.allocator(), false), "studio.lan") != null);
}
