//! The host's answer to a guest's tunnelled request (contracts/pair/pair-contract.md §6, §6a): the
//! server's route subset over the shared set, shaped as server/internal/protocol answers it.
//! Browser twin: browser/js/net/pair/host/responder.js; corpus common/fixtures/pair/routes.json.
const std = @import("std");
const config = @import("../config.zig");
const request = @import("request.zig");
const record = @import("record.zig");
const writes = @import("writes.zig");
const files = @import("files.zig");
const storeMod = @import("store.zig");
const chat = @import("chat.zig");
const pictures = @import("pictures.zig");
const depth = @import("../wire/depth.zig");

pub const Request = request.Request;
pub const Response = request.Response;
pub const Tokens = request.Tokens;
const Store = storeMod.Store;

/// The link a request came over: its tokens, whether it is the host's own editor, and what it may do (§6b).
/// `chat` is the host's shared chat (§6c), null where none is kept; `name` and `link` the guest's own.
pub const Guest = struct { tokens: *Tokens, own: bool = false, access: config.Access = .edit, chat: ?*chat.Chat = null, name: []const u8 = "", link: u32 = 0 };

pub fn json(gpa: std.mem.Allocator, status: u16, value: anytype) !Response {
    return .{ .status = status, .content_type = "application/json", .body = try std.json.Stringify.valueAlloc(gpa, value, .{}) };
}

pub fn fail(gpa: std.mem.Allocator, status: u16, code: []const u8, message: []const u8) !Response {
    return json(gpa, status, .{ .code = code, .message = message });
}

pub fn notFound(gpa: std.mem.Allocator) !Response {
    return fail(gpa, 404, "notFound", "not found");
}

/// A guests' cap passed: the server's own answer when its storage quota is spent.
pub fn full(gpa: std.mem.Allocator) !Response {
    return fail(gpa, 507, "internal", "the host's pairing storage is full");
}

/// §6: a create or a PUT that would not make a record the server's own, refused whole.
fn badFields(gpa: std.mem.Allocator) !Response {
    return fail(gpa, 400, "badRequest", "a field has the wrong type, or the record is over caps.maxRecordBytes");
}

fn recordJson(gpa: std.mem.Allocator, status: u16, r: record.Record) !Response {
    return .{ .status = status, .content_type = "application/json", .body = try record.toJson(gpa, r) };
}

/// The answer to `req`; the caller owns its body.
pub fn respond(gpa: std.mem.Allocator, store: *Store, guest: Guest, req: Request) !Response {
    var buf: [request.max_path_bytes]u8 = undefined;
    var segs: [request.max_segments][]const u8 = undefined;
    // net/http answers a path's `%` that is no escape 400, before any route.
    if (request.malformedEscape(req.path)) return fail(gpa, 400, "badRequest", "a % in the path is not followed by two hex digits");
    const parts = request.segments(&buf, req.path, &segs) orelse return notFound(gpa);
    const m = req.method;
    if (std.mem.eql(u8, m, "POST") and parts.len == 2 and std.mem.eql(u8, parts[0], "auth") and std.mem.eql(u8, parts[1], "token"))
        return json(gpa, 200, .{ .token = guest.tokens.mint(store.io), .expiresAt = 0 });
    const prefix = "Bearer ";
    const auth = req.authorization;
    if (!std.mem.startsWith(u8, auth, prefix) or auth.len == prefix.len or !guest.tokens.has(auth[prefix.len..]))
        return fail(gpa, 401, "unauthorized", "missing or invalid token");
    // §6c: the shared chat takes a viewer's question too (§6b's one write).
    if (std.mem.eql(u8, m, "POST") and parts.len == 2 and std.mem.eql(u8, parts[0], "pair") and std.mem.eql(u8, parts[1], "chat")) return chatRoute(gpa, guest, req);
    if (std.mem.eql(u8, m, "GET") and parts.len == 4 and std.mem.eql(u8, parts[0], "pair") and std.mem.eql(u8, parts[1], "chat") and std.mem.eql(u8, parts[2], "images")) return pictureRoute(gpa, guest, parts[3]);
    // §6b: a viewer reads; any other request is refused before its route and before any charge.
    if (guest.access == .view and !guest.own and !viewerMay(m, req.path)) return fail(gpa, 403, "forbidden", "this guest may view, not edit");
    if (parts.len == 2 and std.mem.eql(u8, parts[0], "llm")) {
        if (std.mem.eql(u8, m, "GET") and std.mem.eql(u8, parts[1], "info")) return json(gpa, 200, .{ .enabled = false });
        if (std.mem.eql(u8, m, "POST") and std.mem.eql(u8, parts[1], "chat")) return fail(gpa, 503, "llmDisabled", "a paired host proxies no assistant");
        return notFound(gpa);
    }
    if (parts.len == 0 or !std.mem.eql(u8, parts[0], "projects")) return notFound(gpa);
    const by_guest = !guest.own;
    if (parts.len == 1) return projectsRoute(gpa, store, req, by_guest);
    if (parts.len == 2) return projectRoute(gpa, store, parts[1], req, by_guest);
    if (parts.len == 4 and std.mem.eql(u8, parts[2], "files")) return files.route(gpa, store, parts[1], parts[3], req, by_guest);
    return notFound(gpa);
}

/// §6b: what a `view` guest may send — every `GET`, a token mint and a message to the shared chat.
pub fn viewerMay(method: []const u8, path: []const u8) bool {
    if (std.mem.eql(u8, method, "GET")) return true;
    if (!std.mem.eql(u8, method, "POST")) return false;
    var buf: [request.max_path_bytes]u8 = undefined;
    var segs: [request.max_segments][]const u8 = undefined;
    const parts = request.segments(&buf, path, &segs) orelse return false;
    if (parts.len != 2) return false;
    const eq = std.mem.eql;
    return (eq(u8, parts[0], "auth") and eq(u8, parts[1], "token")) or (eq(u8, parts[0], "pair") and eq(u8, parts[1], "chat"));
}

fn chatOff(gpa: std.mem.Allocator) !Response {
    return fail(gpa, 409, "chatOff", "the host is not sharing its chat");
}

fn chatRoute(gpa: std.mem.Allocator, guest: Guest, req: Request) !Response {
    const c = guest.chat orelse return chatOff(gpa);
    if (!c.on) return chatOff(gpa);
    // Busy is answered before a byte of the body is parsed or decoded (up to 64 MiB of base64).
    if (c.waiting() >= c.caps.maxChatPending or c.waitingFrom(guest.link) >= c.caps.maxChatPendingPerGuest)
        return fail(gpa, 429, "rateLimited", "the host is still answering earlier messages");
    var body = bodyObject(gpa, req.body, c.caps.maxJsonDepth) orelse return fail(gpa, 400, "badRequest", "invalid JSON body");
    defer body.deinit();
    const said = body.value.object.get("text") orelse return fail(gpa, 400, "badRequest", "a message's text is a string");
    if (said != .string) return fail(gpa, 400, "badRequest", "a message's text is a string");
    const text = std.mem.trim(u8, said.string, " \t\r\n");
    const chars = std.unicode.utf8CountCodepoints(text) catch 0;
    // Decoded with the chat's allocator: the post takes them.
    const images = pictures.decodePosted(c.gpa, body.value.object.get("images"), c.caps) catch |e| return switch (e) {
        error.bad => fail(gpa, 400, "badRequest", "a picture is a PNG, JPEG or WebP of at most caps.maxChatImageBytes and caps.maxChatImageSide, caps.maxChatImages at most"),
        else => e,
    };
    var held: ?[]const pictures.Picture = images;
    defer if (held) |h| pictures.freeAll(c.gpa, h);
    if (chars > c.caps.maxChatChars or (chars == 0 and images.len == 0) or (chars == 0 and text.len != 0))
        return fail(gpa, 400, "badRequest", "a message is 1 to caps.maxChatChars characters, or a picture");
    held = null;
    try c.post(guest.link, guest.name, text, images);
    return .{ .status = 202, .content_type = "application/json", .body = try gpa.dupe(u8, "{}") };
}

/// §6c: a picture the shared chat holds, by its id; anything else is 404, as while it does not share.
fn pictureRoute(gpa: std.mem.Allocator, guest: Guest, id: []const u8) !Response {
    const c = guest.chat orelse return notFound(gpa);
    if (!c.on or !config.isChatImageId(id)) return notFound(gpa);
    const p = c.pictures.get(id) orelse return notFound(gpa);
    return .{ .status = 200, .content_type = p.type.word(), .nosniff = true, .body = try gpa.dupe(u8, p.bytes) };
}

/// A request body as a JSON object, numbers kept as written; null when it is not one or nests
/// deeper than `max_depth` (`caps.maxJsonDepth`, judged before it is parsed).
pub fn bodyObject(gpa: std.mem.Allocator, body: []const u8, max_depth: usize) ?std.json.Parsed(std.json.Value) {
    if (!depth.within(body, max_depth)) return null;
    const mended = if (depth.hasLoneSurrogate(body)) gpa.dupe(u8, body) catch return null else null;
    defer if (mended) |m| gpa.free(m);
    if (mended) |m| depth.mendSurrogates(m);
    var p = std.json.parseFromSlice(std.json.Value, gpa, mended orelse body, .{ .parse_numbers = false, .allocate = if (mended == null) .alloc_if_needed else .alloc_always }) catch return null;
    if (p.value == .object) return p;
    p.deinit();
    return null;
}

fn projectsRoute(gpa: std.mem.Allocator, store: *Store, req: Request, guest: bool) !Response {
    if (std.mem.eql(u8, req.method, "GET")) {
        const recs = try store.list(gpa);
        defer gpa.free(recs);
        var out: std.Io.Writer.Allocating = .init(gpa);
        errdefer out.deinit();
        var js: std.json.Stringify = .{ .writer = &out.writer };
        js.beginObject() catch return error.OutOfMemory;
        js.objectField("projects") catch return error.OutOfMemory;
        js.beginArray() catch return error.OutOfMemory;
        for (recs) |r| record.write(&js, r) catch return error.OutOfMemory;
        js.endArray() catch return error.OutOfMemory;
        js.endObject() catch return error.OutOfMemory;
        return .{ .status = 200, .content_type = "application/json", .body = try out.toOwnedSlice() };
    }
    if (!std.mem.eql(u8, req.method, "POST")) return notFound(gpa);
    var body = bodyObject(gpa, req.body, store.caps.maxJsonDepth) orelse return fail(gpa, 400, "badRequest", "invalid JSON body");
    defer body.deinit();
    const r = writes.create(store, body.value.object, guest) catch |e| return switch (e) {
        error.OutOfMemory => e,
        error.bad => badFields(gpa),
        else => full(gpa),
    };
    return recordJson(gpa, 201, r);
}

fn projectRoute(gpa: std.mem.Allocator, store: *Store, id: []const u8, req: Request, guest: bool) !Response {
    const m = req.method;
    if (std.mem.eql(u8, m, "GET")) {
        const e = store.get(id) orelse return notFound(gpa);
        var res = Response{ .status = 200 };
        res.setEtag(e.record.version);
        if (req.if_none_match.len != 0 and etagMatches(req.if_none_match, res.etag())) {
            res.status = 304;
            return res;
        }
        var out: std.Io.Writer.Allocating = .init(gpa);
        errdefer out.deinit();
        var js: std.json.Stringify = .{ .writer = &out.writer };
        js.beginObject() catch return error.OutOfMemory;
        js.objectField("project") catch return error.OutOfMemory;
        record.write(&js, e.record) catch return error.OutOfMemory;
        if (e.layout) |l| {
            js.objectField("layout") catch return error.OutOfMemory;
            js.print("{s}", .{l}) catch return error.OutOfMemory;
        }
        js.endObject() catch return error.OutOfMemory;
        res.content_type = "application/json";
        res.body = try out.toOwnedSlice();
        return res;
    }
    if (std.mem.eql(u8, m, "DELETE")) {
        if (store.get(id) == null) return notFound(gpa);
        return fail(gpa, 403, "forbidden", "a paired guest cannot delete the host's project");
    }
    if (!std.mem.eql(u8, m, "PUT")) return notFound(gpa);
    var body = bodyObject(gpa, req.body, store.caps.maxJsonDepth) orelse return fail(gpa, 400, "badRequest", "invalid JSON body");
    defer body.deinit();
    const r = writes.update(store, id, body.value.object, guest) catch |e| return switch (e) {
        error.notFound => notFound(gpa),
        error.conflict => fail(gpa, 409, "conflict", "stale version"),
        error.full => full(gpa),
        error.bad => badFields(gpa),
        else => e,
    };
    return recordJson(gpa, 200, r);
}

fn etagMatches(header: []const u8, etag: []const u8) bool {
    var it = std.mem.splitScalar(u8, header, ',');
    while (it.next()) |raw| {
        var t = std.mem.trim(u8, raw, " \t");
        if (std.mem.startsWith(u8, t, "W/")) t = t[2..];
        if (std.mem.eql(u8, t, etag) or std.mem.eql(u8, t, "*")) return true;
    }
    return false;
}
