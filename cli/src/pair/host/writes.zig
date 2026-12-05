//! The store's three writes (contracts/pair/pair-contract.md §6): a create, a version-guarded
//! patch and a file, each charged to the guests' caps when a guest made it and announced once
//! accepted. Browser twin: `create`, `update`, `putFile` of browser/js/net/pair/host/store.js.
const std = @import("std");
const record = @import("record.zig");
const storeMod = @import("store.zig");

const Store = storeMod.Store;
const Record = record.Record;
const ObjectMap = std.json.ObjectMap;

/// The compact JSON text of a body's `layout`, or null when absent or null; owned.
pub fn layoutOf(gpa: std.mem.Allocator, o: ObjectMap) !?[]u8 {
    const v = o.get("layout") orelse return null;
    if (v == .null) return null;
    return try std.json.Stringify.valueAlloc(gpa, v, .{});
}

/// The bytes of `r` as an `event` carries it, in the arena `a`; `bad` past `caps.maxRecordBytes` (§6).
fn wireSize(s: *const Store, a: std.mem.Allocator, r: Record) storeMod.Error!usize {
    const n = (try record.toJson(a, r)).len;
    return if (n > s.caps.maxRecordBytes) error.bad else n;
}

/// A new project from a create body, version 0; `bad`, nothing changed, for a mistyped field or a record too large.
pub fn create(s: *Store, o: ObjectMap, guest: bool) storeMod.Error!Record {
    if (!record.wellTyped(o, record.create_fields, s.caps.maxRecordSide)) return error.bad;
    var arena = std.heap.ArenaAllocator.init(s.gpa);
    defer arena.deinit();
    const a = arena.allocator();
    const now = s.now();
    var idb: [12]u8 = undefined;
    var r = Record{ .id = s.newId(&idb), .createdAt = now, .updatedAt = now };
    try record.apply(a, &r, o, record.create_fields);
    if (r.name.len == 0) r.name = "Untitled";
    r.blank = r.blankColor.len != 0;
    const layout = try layoutOf(a, o);
    const size = try wireSize(s, a, r) + if (layout) |l| l.len else 0;
    if (guest and (!s.guestProjectRoom() or !s.fits(r.id, "json", size))) return error.full;
    try s.charge(r.id, "json", if (guest) size else 0);
    errdefer s.charge(r.id, "json", 0) catch {};
    const made = if (guest) try s.charged.reserveProject(s.gpa, r.id) else null;
    errdefer if (made) |m| s.gpa.free(m);
    const e = try s.share(r, layout);
    if (made) |m| s.charged.addProject(m);
    s.emit("created", e.record);
    return e.record;
}

/// A PUT: `version` must be the current one; only the fields it names change. `bad` as a create's.
pub fn update(s: *Store, id: []const u8, o: ObjectMap, guest: bool) storeMod.Error!Record {
    const e = s.get(id) orelse return error.notFound;
    const v = o.get("version") orelse std.json.Value{ .integer = 0 };
    const at = record.asInt(v) orelse return error.conflict;
    if (at != e.record.version) return error.conflict;
    if (!record.wellTyped(o, record.patch_fields, s.caps.maxRecordSide)) return error.bad;
    var arena = std.heap.ArenaAllocator.init(s.gpa);
    defer arena.deinit();
    const a = arena.allocator();
    var r = e.record;
    try record.apply(a, &r, o, record.patch_fields);
    const wire = try wireSize(s, a, r);
    // A guest's new colour on a stored blank: the host redraws the picture, as the guest may not (§6a).
    const recolour = guest and e.record.blankColor.len != 0 and e.record.hasImage and r.blankColor.len != 0 and
        !std.mem.eql(u8, r.blankColor, e.record.blankColor);
    const layout: ?[]const u8 = (try layoutOf(a, o)) orelse e.layout;
    const size = if (guest) wire + (if (layout) |l| l.len else 0) else 0;
    if (guest and !s.fits(id, "json", size)) return error.full;
    r.blank = r.blankColor.len != 0;
    s.bump(&r);
    // Staged first, so a charge is never left standing for a write that did not land.
    var staged = try record.Staged.init(s.gpa, r, layout);
    errdefer staged.deinit();
    try s.charge(id, "json", size);
    Store.install(e, staged);
    s.emit("updated", e.record);
    if (recolour) s.queueRecolour(id, e.record.blankColor) catch {};
    return e.record;
}

pub const Written = struct { path: []u8, w: i64, h: i64, hash: [64]u8 = undefined, hashed: bool = false };

/// Stores `bytes` (taken, even on failure) as `kind`; `original` sets the image fields.
pub fn putFile(s: *Store, id: []const u8, kind: []const u8, bytes: []u8, ext: []const u8, w: i64, h: i64, guest: bool) storeMod.Error!Written {
    var taken = false;
    defer if (!taken) s.gpa.free(bytes);
    const e = s.get(id) orelse return error.notFound;
    if (guest and !s.fits(id, kind, bytes.len)) return error.full;
    var out = Written{ .path = try std.fmt.allocPrint(s.gpa, "projects/{s}/{s}.{s}", .{ id, kind, ext }), .w = w, .h = h };
    errdefer s.gpa.free(out.path);
    if (std.mem.eql(u8, kind, "original")) {
        var d: [32]u8 = undefined;
        std.crypto.hash.sha2.Sha256.hash(bytes, &d, .{});
        out.hash = std.fmt.bytesToHex(d, .lower);
        out.hashed = true;
    }
    var r = e.record;
    if (out.hashed) {
        r.hasImage = true;
        r.imageW = w;
        r.imageH = h;
        r.originalHash = &out.hash;
    }
    if (std.mem.eql(u8, kind, "result")) r.hasResult = true;
    s.bump(&r);
    var staged = try record.Staged.init(s.gpa, r, e.layout);
    errdefer staged.deinit();
    const before = s.charged.current(id, kind);
    try s.charge(id, kind, if (guest) bytes.len else 0);
    errdefer s.charge(id, kind, before) catch {};
    try s.setFile(e, kind, bytes, ext);
    taken = true;
    Store.install(e, staged);
    s.emit("updated", e.record);
    return out;
}

test "an update refuses a stale version and bumps an accepted one" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "p1", .name = "N", .version = 3 }, null);
    var p = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":2}", .{});
    defer p.deinit();
    try std.testing.expectError(error.conflict, update(&s, "p1", p.value.object, true));
    var q = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":3,\"name\":\"M\"}", .{});
    defer q.deinit();
    const r = try update(&s, "p1", q.value.object, true);
    try std.testing.expectEqual(@as(i64, 4), r.version);
    try std.testing.expectEqualStrings("M", r.name);
}

test "a guest's new blank colour waits, once per project and newest, for the host to redraw it" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "b1", .name = "B", .blankColor = "#ffffff", .hasImage = true, .imageW = 65535, .imageH = 65535 }, null);
    var host = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":0,\"blankColor\":\"#00ff00\"}", .{});
    defer host.deinit();
    _ = try update(&s, "b1", host.value.object, false);
    try std.testing.expectEqual(@as(usize, 0), s.recolours.items.len);
    for ([_][]const u8{ "{\"version\":1,\"blankColor\":\"#ff0000\"}", "{\"version\":2,\"blankColor\":\"#0000ff\"}" }) |body| {
        var p = try std.json.parseFromSlice(std.json.Value, a, body, .{});
        defer p.deinit();
        _ = try update(&s, "b1", p.value.object, true);
    }
    try std.testing.expectError(error.noFile, s.getFile("b1", "original"));
    const r = s.takeRecolour().?;
    defer a.free(r.id);
    try std.testing.expectEqualStrings("#0000ff", &r.color);
    try std.testing.expect(s.takeRecolour() == null);
}

test "a mistyped field or a record over caps.maxRecordBytes changes nothing" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var s = Store{ .gpa = a, .io = threaded.io(), .caps = .{ .maxRecordBytes = 200 } };
    defer s.deinit();
    _ = try s.share(.{ .id = "p1", .name = "N", .version = 3 }, null);
    const long = "{\"version\":3,\"description\":\"" ++ &@as([200]u8, @splat('d')) ++ "\"}";
    for ([_][]const u8{ "{\"version\":3,\"name\":7}", "{\"version\":3,\"keywords\":[1]}", long }) |body| {
        var p = try std.json.parseFromSlice(std.json.Value, a, body, .{});
        defer p.deinit();
        try std.testing.expectError(error.bad, update(&s, "p1", p.value.object, true));
        try std.testing.expectError(error.bad, create(&s, p.value.object, true));
    }
    try std.testing.expectEqual(@as(i64, 3), s.get("p1").?.record.version);
    try std.testing.expectEqual(@as(usize, 1), s.entries.count());
    try std.testing.expectEqual(@as(usize, 0), s.charged.total + s.charged.projects());
}

test "a create, share, update or file that runs out of memory leaves the store and its charges as they were" {
    const a = std.testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    var failing = std.testing.FailingAllocator.init(a, .{});
    var s = Store{ .gpa = failing.allocator(), .io = threaded.io() };
    defer s.deinit();
    _ = try s.share(.{ .id = "p1", .name = "Old", .version = 3 }, null);
    var p = try std.json.parseFromSlice(std.json.Value, a, "{\"name\":\"New\"}", .{});
    defer p.deinit();
    var k: usize = 0;
    while (true) : (k += 1) {
        failing.fail_index = failing.alloc_index + k;
        if (create(&s, p.value.object, true)) |_| break else |e| try std.testing.expectEqual(error.OutOfMemory, e);
        try std.testing.expectEqual(@as(usize, 0), s.charged.projects() + s.charged.total);
        try std.testing.expectEqual(@as(usize, 1), s.entries.count());
    }
    failing.fail_index = std.math.maxInt(usize);
    try std.testing.expectEqual(@as(usize, 1), s.charged.projects());
    k = 0;
    while (true) : (k += 1) {
        failing.fail_index = failing.alloc_index + k;
        if (s.share(.{ .id = "p1", .name = "Again", .version = 4 }, null)) |_| break else |_| {}
        try std.testing.expectEqualStrings("Old", s.get("p1").?.record.name);
    }
    try std.testing.expectEqualStrings("Again", s.get("p1").?.record.name);
    var u = try std.json.parseFromSlice(std.json.Value, a, "{\"version\":4,\"name\":\"M\"}", .{});
    defer u.deinit();
    const before = s.charged.total;
    k = 0;
    while (true) : (k += 1) {
        failing.fail_index = failing.alloc_index + k;
        if (update(&s, "p1", u.value.object, true)) |_| break else |e| try std.testing.expectEqual(error.OutOfMemory, e);
        try std.testing.expectEqual(before, s.charged.total);
        try std.testing.expectEqual(@as(i64, 4), s.get("p1").?.record.version);
    }
    const charged = s.charged.total;
    k = 0;
    while (true) : (k += 1) {
        failing.fail_index = failing.alloc_index + k;
        const w = putFile(&s, "p1", "result", try a.dupe(u8, "pic"), "png", 1, 1, true) catch |e| {
            try std.testing.expectEqual(error.OutOfMemory, e);
            try std.testing.expectEqual(charged, s.charged.total);
            try std.testing.expectError(error.noFile, s.getFile("p1", "result"));
            continue;
        };
        s.gpa.free(w.path);
        break;
    }
    try std.testing.expectEqual(charged + 3, s.charged.total);
}
