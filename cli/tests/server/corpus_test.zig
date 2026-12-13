//! The cli's server client walked over common/fixtures/server/: every call builds the corpus request
//! exactly and decodes the corpus answer into its own types; the feed's hello and events likewise.
const std = @import("std");
const errors = @import("../../src/server/errors.zig");
const connect = @import("../../src/server/connect.zig");
const parse = @import("../../src/server/parse.zig");
const fx = @import("../fixture_corpus.zig");
const rig = @import("corpus_rig.zig");
const testing = std.testing;
const Error = errors.Error;

const p1 = "p_seed1_a";
const p2 = "p_seed2_b";
const missing = "p_gone9_z";
const walked = [_][]const u8{
    "token-mint",        "session",            "session-refused", "token-refused",      "list",                "list-paged",
    "get",               "get-blank",          "get-missing",     "create-from-file",   "update-layout",       "update-name",
    "update-conflict",   "update-missing",     "update-color",    "update-color-clear", "update-description",  "update-keywords",
    "update-expiry",     "update-blank-color", "file-get",        "file-get-result",    "file-get-chat",       "file-get-missing",
    "file-put-original", "file-put-result",    "file-put-chat",   "file-delete",        "file-delete-refused", "delete",
    "delete-missing",
};
const not_made = [_][2][]const u8{
    .{ "token-mint-invite", "the cli mints no invites" },
    .{ "list-limit", "a list walks the cursor without ?limit=" },
    .{ "get-not-modified", "a project read never revalidates" },
    .{ "create", "a project is created from its file, its size uploaded with it" },
    .{ "create-from-page", "a project is created from its file, its size uploaded with it" },
    .{ "update", "a layout push leaves the name alone (update-layout)" },
};
/// Not made here: the /llm client is common/fixtures/llm/providerWire/server.json.
const llm_cases = [_][]const u8{ "llm-info", "llm-chat", "llm-chat-foreign-prompt", "llm-off" };

const Fixture = struct {
    w: fx.Walk,
    fn begin(self: *Fixture) !void {
        self.w = fx.Walk.start();
        try rig.load(self.w.alloc(), self.w.io());
    }
};

fn walk(f: *Fixture, names: []const []const u8) !void {
    try rig.play(f.w.alloc(), names);
}

fn done() !void {
    try testing.expect(rig.drained());
}

test "server corpus: every case is walked or named as not made" {
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    for (rig.exchanges.object.get("cases").?.array.items) |c| {
        const name = c.object.get("name").?.string;
        var placed = false;
        for (walked) |n| placed = placed or std.mem.eql(u8, n, name);
        for (not_made) |n| placed = placed or std.mem.eql(u8, n[0], name);
        for (llm_cases) |n| placed = placed or std.mem.eql(u8, n, name);
        if (!placed) std.debug.print("server corpus: case {s} is neither walked nor named\n", .{name});
        try testing.expect(placed);
    }
}

test "server corpus: a session probes, a dead token mints once and is refused, an admin mints" {
    const a = testing.allocator;
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    try walk(&f, &.{"session"});
    const ok = try connect.resolveToken(a, undefined, rig.base, "tok-session", rig.run);
    defer a.free(ok.token);
    try testing.expect(ok.kind == .session);
    try done();
    try walk(&f, &.{ "session-refused", "token-refused" });
    try testing.expectError(Error.Unauthorized, connect.resolveToken(a, undefined, rig.base, "tok-wrong", rig.run));
    try done();
    try walk(&f, &.{"token-mint"});
    const body = try connect.issueToken(a, undefined, rig.base, "Bearer tok-admin", rig.run);
    defer a.free(body);
    const token = try parse.parseToken(a, body);
    defer a.free(token);
    try testing.expectEqualStrings(rig.answer("token-mint").object.get("json").?.object.get("token").?.string, token);
    try done();
}

test "server corpus: every list page decodes into ProjectInfo whole" {
    const a = testing.allocator;
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    for ([_][]const u8{ "list", "list-paged" }) |name| {
        try walk(&f, &.{name});
        var c = try rig.client(a, "tok-session");
        defer c.deinit();
        const infos = try c.listProjectInfos();
        defer parse.freeProjectList(a, infos);
        try done();
        var i: usize = 0;
        for (rig.caseNamed(name).object.get("steps").?.array.items) |s| {
            for (s.object.get("response").?.object.get("json").?.object.get("projects").?.array.items) |p| {
                const o = p.object;
                const got = infos[i];
                i += 1;
                try testing.expectEqualStrings(o.get("name").?.string, got.name);
                try testing.expectEqual(o.get("createdAt").?.integer, got.created_at);
                try testing.expectEqual(o.get("updatedAt").?.integer, got.updated_at);
                try testing.expectEqual(o.get("imageW").?.integer, got.w);
                try testing.expectEqual(o.get("imageH").?.integer, got.h);
                try testing.expectEqualStrings(if (o.get("color")) |v| v.string else "", got.color);
                try testing.expectEqualStrings(if (o.get("description")) |v| v.string else "", got.description);
                const kws = if (o.get("keywords")) |v| v.array.items else &.{};
                try testing.expectEqual(kws.len, got.keywords.len);
                for (kws, got.keywords) |want, have| try testing.expectEqualStrings(want.string, have);
            }
        }
        try testing.expectEqual(i, infos.len);
    }
}

test "server corpus: a project read hands back the answer whole, its fields readable" {
    const a = testing.allocator;
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    var c = try rig.client(a, "tok-session");
    defer c.deinit();
    for ([_][2][]const u8{ .{ "get", p1 }, .{ "get-blank", p2 } }) |g| {
        try walk(&f, &.{g[0]});
        const body = try c.getProject(g[1]);
        defer a.free(body);
        try done();
        const got = try std.json.parseFromSlice(std.json.Value, a, body, .{});
        defer got.deinit();
        const want = rig.answer(g[0]).object.get("json").?;
        try testing.expect(rig.jsonEql(want, got.value));
        try testing.expectEqual(want.object.get("project").?.object.get("version").?.integer, try parse.parseProjectVersion(a, body));
    }
    try walk(&f, &.{"get-missing"});
    try testing.expectError(Error.NotFound, c.getProject(missing));
    try done();
}

test "server corpus: creates and guarded updates build the corpus bodies" {
    const a = testing.allocator;
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    var c = try rig.client(a, "tok-session");
    defer c.deinit();
    try walk(&f, &.{"create-from-file"});
    const req = rig.request("create-from-file").object.get("json").?.object;
    const id = try c.createProject(req.get("name").?.string, req.get("source").?.string);
    defer a.free(id);
    try testing.expectEqualStrings(rig.answer("create-from-file").object.get("json").?.object.get("id").?.string, id);
    try done();
    try walk(&f, &.{"update-layout"});
    try c.updateProject(p1, "{\"lines\":[]}", 3);
    try done();
    try walk(&f, &.{"update-name"});
    try c.updateProjectName(p1, "Renamed", 3);
    try done();
    try walk(&f, &.{"update-color"});
    try c.updateProjectColor(p1, "#00aaff", 3);
    try done();
    try walk(&f, &.{"update-color-clear"});
    try c.updateProjectColor(p1, "", 3);
    try done();
    try walk(&f, &.{"update-description"});
    try c.updateProjectDescription(p1, "Morning fog", 3);
    try done();
    try walk(&f, &.{"update-keywords"});
    try c.updateProjectKeywords(p1, &.{ "dock", "gull" }, 3);
    try done();
    try walk(&f, &.{"update-expiry"});
    try c.updateProjectExpiry(p1, 4102444800000, 3);
    try done();
    try walk(&f, &.{"update-blank-color"});
    try c.updateProjectBlankColor(p2, "#000000", 1);
    try done();
    try walk(&f, &.{"update-conflict"});
    try testing.expectError(Error.Conflict, c.updateProjectName(p1, "Late", 2));
    try done();
    try walk(&f, &.{"update-missing"});
    try testing.expectError(Error.NotFound, c.updateProjectName(missing, "Late", 0));
    try done();
}

test "server corpus: files download whole, upload with their query, and delete" {
    const a = testing.allocator;
    var f: Fixture = undefined;
    try f.begin();
    defer f.w.stop();
    var c = try rig.client(a, "tok-session");
    defer c.deinit();
    for ([_][3][]const u8{ .{ "file-get", p1, "original" }, .{ "file-get-result", p1, "result" }, .{ "file-get-chat", p1, "chat" } }) |g| {
        try walk(&f, &.{g[0]});
        const bytes = try c.downloadFile(g[1], g[2]);
        defer a.free(bytes);
        var want: [64]u8 = undefined;
        try testing.expectEqualSlices(u8, try std.fmt.hexToBytes(&want, rig.answer(g[0]).object.get("bodyHex").?.string), bytes);
        try done();
    }
    try walk(&f, &.{"file-get-missing"});
    try testing.expectError(Error.NotFound, c.downloadFile(p2, "original"));
    try done();
    for ([_][5][]const u8{
        .{ "file-put-original", p2, "original", "png", "\x01\x02\x03" },
        .{ "file-put-result", p1, "result", "png", "\x06\x07" },
        .{ "file-put-chat", p1, "chat", "json", "{}" },
    }) |u| {
        try walk(&f, &.{u[0]});
        const q = rig.request(u[0]).object.get("query").?.object;
        const w = try std.fmt.parseInt(usize, q.get("w").?.string, 10);
        const h = try std.fmt.parseInt(usize, q.get("h").?.string, 10);
        try c.uploadFile(u[1], u[2], u[4], u[3], w, h);
        try done();
    }
    try walk(&f, &.{"file-delete"});
    try c.deleteFile(p1, "chat");
    try done();
    try walk(&f, &.{"file-delete-refused"});
    try testing.expectError(Error.HttpFailed, c.deleteFile(p1, "original"));
    try done();
    try walk(&f, &.{ "delete", "delete-missing" });
    try c.deleteProject(p1);
    try testing.expectError(Error.NotFound, c.deleteProject(missing));
    try done();
}
