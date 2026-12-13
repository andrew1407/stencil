//! The host's side at the console (contracts/pair/pair-contract.md §1, §6a): its editor as a guest
//! of its own responder, the open picture shared as a host project the session then syncs with,
//! and the focus that leads the guests there. Twin: `host`, `#relink` of controller.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const server = @import("../../../server/client.zig");
const image = @import("../../../media/image.zig");
const args = @import("../../../args.zig");
const logo = @import("../../../app/logo.zig");
const msg = @import("../../../app/messages.zig");
const netWait = @import("../../netWait.zig");
const remoteEvents = @import("../../remoteEvents.zig");
const Session = @import("../../session.zig").Session;

/// A server client over the pairing's tunnel, kept with the session's servers but never
/// remembered: a pair address joins no list that outlives the pairing (§7).
pub fn connectTo(session: *Session, io: std.Io, address: []const u8) !*server.Client {
    if (session.findServer(address)) |c| return c;
    var client = try server.connect(session.gpa, io, address, null);
    client.transport = netWait.transport;
    session.servers.append(session.gpa, client) catch |e| {
        client.deinit();
        return e;
    };
    return &session.servers.items[session.servers.items.len - 1];
}

pub fn connectOwn(session: *Session, io: std.Io, p: *pair.Pairing) !void {
    const st = p.status();
    _ = try connectTo(session, io, st.address());
}

/// Whether the session's project is one of the host at `address`.
pub fn onHost(session: *const Session, address: []const u8) bool {
    return session.remote_url != null and std.mem.eql(u8, session.remote_url.?, address);
}

/// Which picture the session holds, 0 for none, cheap enough for every prompt.
pub fn markOf(session: *const Session) u64 {
    return if (session.original == null) 0 else session.original_gen;
}

fn upload(session: *Session, client: *server.Client, id: []const u8) !void {
    const original = session.original orelse return;
    const bytes = try image.encode(session.gpa, original, .png);
    defer session.gpa.free(bytes);
    try client.uploadFile(id, "original", bytes, "png", original.width, original.height);
}

/// The shared project holds the open picture at `version`: the layout over it follows (§6a: in place).
fn held(session: *Session, version: i64) void {
    session.remote_version = version;
    session.pair.shared_mark = markOf(session);
    remoteEvents.pushResult(session);
}

/// The picture the session just loaded is its host project's own stored one: nothing new to share.
pub fn loadedShared(session: *Session) void {
    if (onHost(session, session.pair.address())) session.pair.shared_mark = markOf(session);
}

/// The open picture as a new host project, and the session switched to sync with it; one whose
/// picture did not arrive is unshared again, the session left on what it held.
fn shareOpen(session: *Session, p: *pair.Pairing, client: *server.Client) !void {
    const name = session.label orelse "Untitled";
    const id = try client.createProject(name, "");
    defer session.gpa.free(id);
    errdefer {
        p.lock();
        if (p.host) |h| _ = h.store.unshare(id);
        p.unlock();
    }
    try upload(session, client, id);
    const version = try client.getProjectVersion(id);
    try session.setRemote(client.base, id);
    session.sync = true;
    held(session, version);
    session.openEvents(client);
    logo.print(msg.pair_shared, .{name});
}

fn putPicture(session: *Session, client: *server.Client, id: []const u8) !void {
    try upload(session, client, id);
    held(session, try client.getProjectVersion(id));
}

/// As host: shares what the editor shows (while leading) and leads the guests to it, or to an
/// empty editor; a host that stops leading sends nothing more. A share that failed waits for
/// another picture or a `/pair lead`, never the next boundary.
pub fn lead(session: *Session, p: *pair.Pairing) void {
    const st = p.status();
    if (st.state != .hosting) return;
    if (!session.pair.lead) {
        session.pair.led_len = null;
        return p.setFocus(false, null, "");
    }
    const address = st.address();
    const client = session.findServer(address) orelse return;
    const mark = markOf(session);
    if (mark != 0 and mark == session.pair.failed_mark) return;
    const shared = session.hasImage() and onHost(session, address);
    const put = if (!session.hasImage()) {} else if (!shared) shareOpen(session, p, client) else if (mark != session.pair.shared_mark) putPicture(session, client, session.remote_id.?);
    put catch |e| {
        session.pair.failed_mark = mark;
        logo.err(msg.pair_failed, .{@errorName(e)});
        return;
    };
    session.pair.failed_mark = 0;
    const id: ?[]const u8 = if (session.hasImage() and onHost(session, address)) session.remote_id.? else null;
    if (session.pair.leadChanged(id)) p.setFocus(true, id, session.label orelse "");
}

test "a pair address is never remembered as a server the assistant may name" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var session = Session{ .gpa = a };
    defer session.deinit();
    const p = session.pair.get(a, threaded.io()) orelse return error.NoPairing;
    try p.startHosting();
    try connectOwn(&session, threaded.io(), p);
    try std.testing.expectEqual(@as(usize, 1), session.servers.items.len);
    try std.testing.expectEqual(@as(usize, 0), session.known_servers.items.len);
}

/// As host: each blank a guest recoloured (§6a), redrawn at its stored original's own size with the
/// pump's lock let go for the encode; one with no original, or past `BLANK_MAX_PX`, keeps its picture.
pub fn redrawRecoloured(session: *Session, p: *pair.Pairing) void {
    while (true) {
        p.lock();
        const job = if (p.host) |h| h.store.takeRecolour() else null;
        const size = if (job) |j| (if (p.host.?.store.getFile(j.id, "original")) |f| image.dims(f.bytes) else |_| null) else null;
        p.unlock();
        const j = job orelse return;
        defer session.gpa.free(j.id);
        const d = size orelse continue;
        const png = blankPng(session.gpa, &j.color, d.width, d.height) orelse continue;
        p.lock();
        defer p.unlock();
        const e = if (p.host) |h| h.store.get(j.id) else null;
        if (e == null or !std.mem.eql(u8, e.?.record.blankColor, &j.color)) {
            session.gpa.free(png);
            continue;
        }
        const out = pair.hostWrites.putFile(&p.host.?.store, j.id, "original", png, "png", @intCast(d.width), @intCast(d.height), false) catch continue;
        session.gpa.free(out.path);
    }
}

/// A solid `#rrggbb` PNG at w×h, or null past the side a new blank may have here.
fn blankPng(gpa: std.mem.Allocator, color: []const u8, w: usize, h: usize) ?[]u8 {
    if (color.len != 7 or color[0] != '#' or w == 0 or h == 0 or w > args.BLANK_MAX_PX or h > args.BLANK_MAX_PX) return null;
    var rgb: [3]u8 = undefined;
    _ = std.fmt.hexToBytes(&rgb, color[1..]) catch return null;
    const px = gpa.alloc(u8, w * h * 4) catch return null;
    defer gpa.free(px);
    var i: usize = 0;
    while (i < px.len) : (i += 4) @memcpy(px[i..][0..4], &[4]u8{ rgb[0], rgb[1], rgb[2], 255 });
    return image.encode(gpa, .{ .width = w, .height = h, .pixels = px }, .png) catch null;
}

test "a guest's recolour is redrawn at the stored original's size, never the record's" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var session = Session{ .gpa = a };
    defer session.deinit();
    const p = session.pair.get(a, threaded.io()) orelse return error.NoPairing;
    try p.startHosting();
    var px: [4 * 3 * 4]u8 = @splat(255);
    const white = try image.encode(a, .{ .width = 4, .height = 3, .pixels = &px }, .png);
    p.lock();
    const store = &p.host.?.store;
    for ([_][]const u8{ "b1", "b2" }) |id| {
        _ = try store.share(.{ .id = id, .name = "B", .blankColor = "#ff0000", .hasImage = true, .imageW = 65535, .imageH = 65535 }, null);
        try store.queueRecolour(id, "#ff0000");
    }
    try store.setFile(store.get("b1").?, "original", white, "png");
    p.unlock();
    redrawRecoloured(&session, p);
    p.lock();
    defer p.unlock();
    var img = try image.decode(a, (try store.getFile("b1", "original")).bytes);
    defer img.deinit(a);
    try std.testing.expectEqual(@as(usize, 4), img.width);
    try std.testing.expectEqualSlices(u8, &.{ 255, 0, 0, 255 }, img.pixels[0..4]);
    try std.testing.expectError(error.noFile, store.getFile("b2", "original"));
    try std.testing.expect(store.takeRecolour() == null);
}

test "a new picture of the same size reads as new, so the host shares it again" {
    const a = std.testing.allocator;
    var session = Session{ .gpa = a };
    defer session.deinit();
    try std.testing.expectEqual(@as(u64, 0), markOf(&session));
    var marks: [2]u64 = undefined;
    for (&marks) |*m| {
        const px = try a.alloc(u8, 2 * 2 * 4);
        @memset(px, 7);
        try session.loadImage(.{ .width = 2, .height = 2, .pixels = px }, "blank", true, .png, null);
        m.* = markOf(&session);
    }
    try std.testing.expect(marks[0] != 0 and marks[0] != marks[1]);
}
