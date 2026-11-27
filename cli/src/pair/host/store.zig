//! The host's shared set as the server's ProjectRecords (contracts/pair/pair-contract.md §6): one
//! version counter per project for the pairing's life, the layout and file bytes, the guests'
//! caps, and every accepted write announced. Browser twin: browser/js/net/pair/host/store.js.
const std = @import("std");
const config = @import("../config.zig");
const record = @import("record.zig");
const charges = @import("charges.zig");
const Blob = @import("../wire/blob.zig").Blob;

pub const Record = record.Record;

/// `bytes` is `blob`'s; a response sending the file holds the blob too.
pub const File = struct { bytes: []u8, ext: []u8, blob: *Blob };

pub const Entry = struct {
    /// The map's key, stable across commits.
    id: []u8,
    arena: std.heap.ArenaAllocator,
    record: Record,
    /// Compact JSON text, or null for none.
    layout: ?[]const u8,
    files: std.StringArrayHashMapUnmanaged(File) = .empty,
};

/// Hears each accepted write as a project-event's JSON text (the store keeps it).
pub const Announce = struct {
    ctx: ?*anyopaque = null,
    func: ?*const fn (ctx: ?*anyopaque, json: []const u8) void = null,
};

/// A blank a guest recoloured (§6a), redrawn by the host's editor outside the pump: `id` is owned.
pub const Recolour = struct { id: []u8, color: [7]u8 };

pub const Error = error{ notFound, conflict, full, bad, noFile, OutOfMemory };

pub const Store = struct {
    gpa: std.mem.Allocator,
    io: std.Io,
    caps: config.Caps = .{},
    announce: Announce = .{},
    recolours: std.ArrayList(Recolour) = .empty,
    entries: std.StringArrayHashMapUnmanaged(*Entry) = .empty,
    charged: charges.Charges = .{},

    pub fn deinit(self: *Store) void {
        for (self.entries.values()) |e| self.freeEntry(e);
        self.entries.deinit(self.gpa);
        self.charged.deinit(self.gpa);
        for (self.recolours.items) |r| self.gpa.free(r.id);
        self.recolours.deinit(self.gpa);
    }

    /// One waiting redraw per project, its newest colour; a colour that is no `#rrggbb` waits for none.
    pub fn queueRecolour(self: *Store, id: []const u8, color: []const u8) !void {
        if (color.len != 7) return;
        for (self.recolours.items) |*r| if (std.mem.eql(u8, r.id, id)) {
            r.color = color[0..7].*;
            return;
        };
        const own = try self.gpa.dupe(u8, id);
        errdefer self.gpa.free(own);
        try self.recolours.append(self.gpa, .{ .id = own, .color = color[0..7].* });
    }

    pub fn takeRecolour(self: *Store) ?Recolour {
        return if (self.recolours.items.len == 0) null else self.recolours.orderedRemove(0);
    }

    fn freeEntry(self: *Store, e: *Entry) void {
        for (e.files.keys(), e.files.values()) |k, f| {
            self.gpa.free(k);
            f.blob.release(self.gpa);
            self.gpa.free(f.ext);
        }
        e.files.deinit(self.gpa);
        e.arena.deinit();
        self.gpa.free(e.id);
        self.gpa.destroy(e);
    }

    pub fn now(self: *Store) i64 {
        return std.Io.Clock.real.now(self.io).toMilliseconds();
    }

    pub fn get(self: *Store, id: []const u8) ?*Entry {
        return self.entries.get(id);
    }

    /// Keeps `rec` and `layout` in the entry's own arena, the old arena's then dropped.
    pub fn commit(self: *Store, e: *Entry, rec: Record, layout: ?[]const u8) !void {
        install(e, try record.Staged.init(self.gpa, rec, layout));
    }

    /// `staged` (taken) becomes the entry's record and layout; it cannot fail.
    pub fn install(e: *Entry, staged: record.Staged) void {
        e.arena.deinit();
        e.arena = staged.arena;
        e.record = staged.record;
        e.layout = staged.layout;
    }

    /// Adds `rec` (version and the rest as given) with `layout`; replaces one of the same id.
    pub fn share(self: *Store, rec: Record, layout: ?[]const u8) !*Entry {
        const e = blk: {
            const id = try self.gpa.dupe(u8, rec.id);
            errdefer self.gpa.free(id);
            const made = try self.gpa.create(Entry);
            made.* = .{ .id = id, .arena = std.heap.ArenaAllocator.init(self.gpa), .record = .{}, .layout = null };
            break :blk made;
        };
        errdefer self.freeEntry(e);
        var r = rec;
        r.blank = r.blankColor.len != 0;
        try self.commit(e, r, layout);
        try self.entries.ensureUnusedCapacity(self.gpa, 1);
        if (self.entries.fetchSwapRemove(e.id)) |old| self.freeEntry(old.value);
        self.entries.putAssumeCapacityNoClobber(e.id, e);
        return e;
    }

    pub fn unshare(self: *Store, id: []const u8) bool {
        const kv = self.entries.fetchSwapRemove(id) orelse return false;
        self.charged.dropProject(self.gpa, id);
        self.announceDeleted(kv.value.record.id);
        self.freeEntry(kv.value);
        return true;
    }

    pub fn fits(self: *Store, id: []const u8, slot: []const u8, n: usize) bool {
        return self.charged.fits(id, slot, n, self.caps.maxGuestBytes);
    }

    pub fn charge(self: *Store, id: []const u8, slot: []const u8, n: usize) !void {
        try self.charged.set(self.gpa, id, slot, n);
    }

    pub fn guestProjectRoom(self: *const Store) bool {
        return self.charged.projects() < self.caps.maxGuestProjects;
    }

    /// One more version, and an `updatedAt` that never runs backwards.
    pub fn bump(self: *Store, r: *Record) void {
        r.version += 1;
        r.updatedAt = @max(self.now(), r.updatedAt + 1);
    }

    pub fn emit(self: *Store, event: []const u8, r: Record) void {
        const f = self.announce.func orelse return;
        var out: std.Io.Writer.Allocating = .init(self.gpa);
        defer out.deinit();
        var js: std.json.Stringify = .{ .writer = &out.writer };
        js.beginObject() catch return;
        js.objectField("type") catch return;
        js.write("project-event") catch return;
        js.objectField("event") catch return;
        js.write(event) catch return;
        js.objectField("project") catch return;
        record.write(&js, r) catch return;
        js.endObject() catch return;
        f(self.announce.ctx, out.written());
    }

    fn announceDeleted(self: *Store, id: []const u8) void {
        const f = self.announce.func orelse return;
        const json = std.json.Stringify.valueAlloc(self.gpa, .{ .type = "project-event", .event = "deleted", .project = .{ .id = id } }, .{}) catch return;
        defer self.gpa.free(json);
        f(self.announce.ctx, json);
    }

    /// Every shared record, `updatedAt` descending.
    pub fn list(self: *Store, gpa: std.mem.Allocator) ![]Record {
        const out = try gpa.alloc(Record, self.entries.count());
        for (self.entries.values(), out) |e, *r| r.* = e.record;
        std.mem.sort(Record, out, {}, struct {
            fn newer(_: void, a: Record, b: Record) bool {
                return a.updatedAt > b.updatedAt;
            }
        }.newer);
        return out;
    }

    pub fn getFile(self: *Store, id: []const u8, kind: []const u8) Error!File {
        const e = self.get(id) orelse return error.notFound;
        return e.files.get(kind) orelse error.noFile;
    }

    /// Stores `bytes` (taken on success) as `kind`; a rewrite lets go of the old, kept by any response still sending it.
    pub fn setFile(self: *Store, e: *Entry, kind: []const u8, bytes: []u8, ext: []const u8) !void {
        const ext_own = try self.gpa.dupe(u8, ext);
        errdefer self.gpa.free(ext_own);
        if (e.files.getPtr(kind)) |old| {
            const blob = try Blob.create(self.gpa, bytes);
            old.blob.release(self.gpa);
            self.gpa.free(old.ext);
            old.* = .{ .bytes = bytes, .ext = ext_own, .blob = blob };
            return;
        }
        const key = try self.gpa.dupe(u8, kind);
        errdefer self.gpa.free(key);
        try e.files.ensureUnusedCapacity(self.gpa, 1);
        e.files.putAssumeCapacity(key, .{ .bytes = bytes, .ext = ext_own, .blob = try Blob.create(self.gpa, bytes) });
    }

    pub fn deleteFile(self: *Store, id: []const u8, kind: []const u8) Error!void {
        const e = self.get(id) orelse return error.notFound;
        try self.charge(id, kind, 0);
        if (e.files.fetchSwapRemove(kind)) |kv| {
            self.gpa.free(kv.key);
            kv.value.blob.release(self.gpa);
            self.gpa.free(kv.value.ext);
        }
    }

    /// A random id the shared set does not hold: `pp` and ten base-36 characters.
    pub fn newId(self: *Store, buf: *[12]u8) []const u8 {
        const chars = "abcdefghijklmnopqrstuvwxyz0123456789";
        while (true) {
            var raw: [10]u8 = undefined;
            self.io.random(&raw);
            buf[0..2].* = "pp".*;
            for (raw, buf[2..]) |b, *c| c.* = chars[b % chars.len];
            if (!self.entries.contains(buf)) return buf;
        }
    }
};
