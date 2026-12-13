//! The file routes a host answers (contracts/pair/pair-contract.md §6, §6a): a stored kind's bytes
//! with the content type the server derives from its `ext`, a write sized by the `w`, `h` query,
//! the filestore-only deletes, and what a guest may never replace. Twin: host/responder.js.
const std = @import("std");
const request = @import("request.zig");
const writes = @import("writes.zig");
const responder = @import("responder.zig");
const storeMod = @import("store.zig");

const Store = storeMod.Store;
const Request = request.Request;
const Response = request.Response;

pub fn isVariant(k: []const u8) bool {
    return k.len == 8 and std.mem.startsWith(u8, k, "variant") and k[7] >= '1' and k[7] <= '8';
}

/// The server's allow-list of file kinds.
pub fn isFileKind(k: []const u8) bool {
    return std.mem.eql(u8, k, "original") or std.mem.eql(u8, k, "result") or isFilestoreOnly(k);
}

/// The kinds that live in the filestore alone, so only they may be deleted on their own.
pub fn isFilestoreOnly(k: []const u8) bool {
    return std.mem.eql(u8, k, "video") or std.mem.eql(u8, k, "chat") or isVariant(k);
}

/// `mediaTypes.json` `surfaces.server.image` with its `mimeOverrides`, and `json`.
const served = [_]struct { []const u8, []const u8 }{
    .{ "png", "image/png" }, .{ "jpg", "image/jpeg" }, .{ "jpeg", "image/jpeg" },       .{ "webp", "image/webp" },
    .{ "gif", "image/gif" }, .{ "bmp", "image/bmp" },  .{ "json", "application/json" },
};
pub const served_image_exts = [_][]const u8{ "png", "jpg", "jpeg", "webp", "gif", "bmp" };

pub fn contentTypeForExt(ext: []const u8) []const u8 {
    const e = if (std.mem.startsWith(u8, ext, ".")) ext[1..] else ext;
    for (served) |s| if (std.ascii.eqlIgnoreCase(s[0], e)) return s[1];
    return "application/octet-stream";
}

const Side = union(enum) { ok: i64, not_int, out_of_range };

/// The `w` or `h` query value: absent or empty is 0; anything else a whole number within 0..`max`.
fn side(query: []const u8, comptime name: []const u8, max: usize) Side {
    var buf: [32]u8 = undefined;
    const raw = (request.queryGet(&buf, query, name) catch return .out_of_range) orelse return .{ .ok = 0 };
    if (raw.len == 0) return .{ .ok = 0 };
    const digits = if (raw[0] == '-') raw[1..] else raw;
    if (digits.len == 0) return .not_int;
    for (digits) |c| if (!std.ascii.isDigit(c)) return .not_int;
    const n = std.fmt.parseInt(i64, raw, 10) catch return .out_of_range;
    if (n < 0 or n > max) return .out_of_range;
    return .{ .ok = n };
}

fn sideOf(gpa: std.mem.Allocator, query: []const u8, comptime name: []const u8, max: usize) !union(enum) { ok: i64, refused: Response } {
    var buf: [64]u8 = undefined;
    return switch (side(query, name, max)) {
        .ok => |n| .{ .ok = n },
        .not_int => .{ .refused = try responder.fail(gpa, 400, "badRequest", name ++ " must be an integer") },
        .out_of_range => .{ .refused = try responder.fail(gpa, 400, "badRequest", std.fmt.bufPrint(&buf, name ++ " must be within 0..{d}", .{max}) catch name) },
    };
}

pub fn route(gpa: std.mem.Allocator, store: *Store, id: []const u8, kind: []const u8, req: Request, guest: bool) !Response {
    const m = req.method;
    const get = std.mem.eql(u8, m, "GET");
    const post = std.mem.eql(u8, m, "POST");
    const del = std.mem.eql(u8, m, "DELETE");
    if (!get and !post and !del) return responder.notFound(gpa);
    if (!isFileKind(kind)) return responder.fail(gpa, 400, "badRequest", "unknown file kind");
    if (get) {
        const f = store.getFile(id, kind) catch return responder.notFound(gpa);
        return .{ .status = 200, .content_type = contentTypeForExt(f.ext), .nosniff = true, .body = f.bytes, .blob = f.blob.retain() };
    }
    if (del) {
        if (!isFilestoreOnly(kind)) return responder.fail(gpa, 400, "badRequest", "that kind goes with the project");
        if (guest and std.mem.eql(u8, kind, "video") and store.get(id) != null)
            return responder.fail(gpa, 403, "forbidden", "only the host removes a project's video");
        store.deleteFile(id, kind) catch |e| return if (e == error.OutOfMemory) e else responder.notFound(gpa);
        return .{ .status = 204 };
    }
    // A guest gives a project its first stored picture, though its create claims `hasImage`, and its
    // first video; one the project already holds is the host's to replace.
    if (guest and (std.mem.eql(u8, kind, "original") or std.mem.eql(u8, kind, "video"))) {
        const what = if (std.mem.eql(u8, kind, "video")) "only the host replaces a project's video" else "only the host replaces a project's image";
        if (store.getFile(id, kind)) |_| return responder.fail(gpa, 403, "forbidden", what) else |_| {}
    }
    const w = switch (try sideOf(gpa, req.query, "w", store.caps.maxRecordSide)) {
        .ok => |n| n,
        .refused => |res| return res,
    };
    const h = switch (try sideOf(gpa, req.query, "h", store.caps.maxRecordSide)) {
        .ok => |n| n,
        .refused => |res| return res,
    };
    var eb: [32]u8 = undefined;
    const raw = (request.queryGet(&eb, req.query, "ext") catch return responder.fail(gpa, 400, "badRequest", "ext is too long")) orelse "";
    var lb: [8]u8 = undefined;
    const ext = extOf(&lb, raw) orelse return responder.fail(gpa, 400, "badRequest", "an ext is 1–8 of 0-9 a-z");
    const bytes = try req.takeBody(store.gpa);
    const wrote = writes.putFile(store, id, kind, bytes, ext, w, h, guest) catch |e| return switch (e) {
        error.full => responder.full(gpa),
        error.OutOfMemory => e,
        else => responder.notFound(gpa),
    };
    defer store.gpa.free(wrote.path);
    if (wrote.hashed) return responder.json(gpa, 201, .{ .path = wrote.path, .w = wrote.w, .h = wrote.h, .originalHash = @as([]const u8, &wrote.hash) });
    return responder.json(gpa, 201, .{ .path = wrote.path, .w = wrote.w, .h = wrote.h });
}

/// The server's ext (`^[0-9a-z]{1,8}$`, filestore/path.go) from a query's, trimmed, lower-cased and
/// without a leading dot; an absent one is `png`, anything else none.
fn extOf(buf: *[8]u8, raw: []const u8) ?[]const u8 {
    if (raw.len == 0) return "png";
    var t = std.mem.trim(u8, raw, " \t\r\n\x0b\x0c");
    if (std.mem.startsWith(u8, t, ".")) t = t[1..];
    if (t.len == 0 or t.len > buf.len) return null;
    for (t, buf[0..t.len]) |c, *o| {
        o.* = std.ascii.toLower(c);
        if (!std.ascii.isDigit(o.*) and !std.ascii.isLower(o.*)) return null;
    }
    return buf[0..t.len];
}

test "an over-long w, h or ext is refused, not read as absent" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "p1", .name = "N" }, null);
    const nines = &@as([35]u8, @splat('9'));
    for ([_][]const u8{ "w=" ++ nines, "h=" ++ nines, "ext=" ++ nines }) |query| {
        const res = try route(a, &s, "p1", "result", .{ .method = "POST", .path = "/projects/p1/files/result", .query = query, .body = "x" }, true);
        defer a.free(res.body);
        try std.testing.expectEqual(@as(u16, 400), res.status);
    }
    try std.testing.expectError(error.noFile, s.getFile("p1", "result"));
    try std.testing.expectEqual(@as(i64, 0), s.get("p1").?.record.version);
}

test "a guest's file for a project whose id is caps.maxIdChars four-byte characters is stored" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    const id: []const u8 = &@as([512]u8, @bitCast(@as([128][4]u8, @splat("\u{1F600}".*))));
    _ = try s.share(.{ .id = id, .name = "N" }, null);
    const res = try route(a, &s, id, "result", .{ .method = "POST", .path = "/", .query = "ext=png&w=1&h=1", .body = "x" }, true);
    defer a.free(res.body);
    try std.testing.expectEqual(@as(u16, 201), res.status);
    try std.testing.expectEqual(@as(usize, 1), s.charged.total);
}

test "a file's GET sends the stored bytes, kept while a rewrite replaces them" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "p1", .name = "N" }, null);
    try s.setFile(s.get("p1").?, "result", try a.dupe(u8, "old"), "png");
    const res = try route(a, &s, "p1", "result", .{ .method = "GET", .path = "/" }, true);
    defer res.deinit(a);
    try std.testing.expect(res.body.ptr == (try s.getFile("p1", "result")).bytes.ptr);
    try s.setFile(s.get("p1").?, "result", try a.dupe(u8, "new"), "png");
    try std.testing.expectEqualStrings("old", res.body);
}
