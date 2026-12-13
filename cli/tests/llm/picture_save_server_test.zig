//! `/picture save … server` over a faked transport: a picture whose upload fails takes back the
//! project the save had just created (a DELETE of it), so no empty project is left; a save that
//! lands deletes nothing.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const llm = @import("../../src/llm.zig");
const server = @import("../../src/server/client.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const pictures = @import("../../src/console/llm/pictures.zig");
const picture = @import("../../src/console/llm/picture.zig");
const testing = std.testing;

const png_1x1 = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==";

var upload_fails = false;
var seen: [8][64]u8 = undefined;
var seen_len: [8]usize = @splat(0);
var seen_n: usize = 0;

fn note(method: std.http.Method, url: []const u8) void {
    if (seen_n == seen.len) return;
    const line = std.fmt.bufPrint(&seen[seen_n], "{s} {s}", .{ @tagName(method), url["http://localhost:8090".len..] }) catch return;
    seen_len[seen_n] = line.len;
    seen_n += 1;
}

fn saw(want: []const u8) bool {
    for (0..seen_n) |i| if (std.mem.eql(u8, seen[i][0..seen_len[i]], want)) return true;
    return false;
}

fn transport(gpa: std.mem.Allocator, _: std.Io, url: []const u8, method: std.http.Method, _: ?[]const u8, _: []const std.http.Header) server.TransportError![]u8 {
    note(method, url);
    const path = url["http://localhost:8090".len..];
    if (method == .GET and std.mem.startsWith(u8, path, "/projects?") or method == .GET and std.mem.eql(u8, path, "/projects")) return gpa.dupe(u8, "{\"projects\":[]}");
    if (method == .POST and std.mem.eql(u8, path, "/projects")) return gpa.dupe(u8, "{\"id\":\"p_new\",\"version\":0}");
    if (method == .POST and std.mem.startsWith(u8, path, "/projects/p_new/files/original")) {
        if (upload_fails) return server.Error.HttpFailed;
        return gpa.dupe(u8, "{\"path\":\"projects/p_new/original.png\",\"w\":1,\"h\":1}");
    }
    if (method == .GET and std.mem.eql(u8, path, "/projects/p_new")) return gpa.dupe(u8, "{\"project\":{\"id\":\"p_new\",\"version\":1}}");
    if (method == .PUT or method == .DELETE) return gpa.dupe(u8, "");
    return server.Error.HttpFailed;
}

fn saveOnce(fails: bool) !void {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    try session.servers.append(a, .{
        .gpa = a,
        .io = testing.io,
        .base = try a.dupe(u8, "http://localhost:8090"),
        .token = try a.dupe(u8, "t"),
        .auth = try a.dupe(u8, "Bearer t"),
        .credential = try a.dupe(u8, ""),
        .transport = transport,
    });
    var got: llm.ReplyPictures = .{};
    defer got.deinit(a);
    var body: [256]u8 = undefined;
    const reply = try std.fmt.bufPrint(&body, "{{\"text\":\"\",\"images\":[{{\"mediaType\":\"image/png\",\"data\":\"{s}\"}}]}}", .{png_1x1});
    const ex = try llm.extractReplyWith(a, .stencil_server, reply, &got);
    defer ex.deinit(a);
    pictures.keep(&session, testing.io, &got, "save_test", true);
    defer for (session.reply_pictures.items.items) |p| std.Io.Dir.cwd().deleteFile(testing.io, p.path) catch {};
    upload_fails = fails;
    seen_n = 0;
    try picture.doPicture(&session, testing.io, "save 1 server");
    try testing.expect(saw("POST /projects"));
    try testing.expectEqual(fails, saw("DELETE /projects/p_new"));
    const said = if (fails) "could not save the picture" else "saved project \"save_test (generated)\"";
    try testing.expect(std.mem.indexOf(u8, cap.text(), said) != null);
}

test "a server picture save whose upload fails deletes the project it created" {
    try saveOnce(true);
}

test "a server picture save that lands deletes nothing" {
    try saveOnce(false);
}
