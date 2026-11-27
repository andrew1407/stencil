//! What guests' writes hold on a host (contracts/pair/pair-contract.md §6): bytes by project and
//! slot (`json` = record + layout, else a file kind), a rewrite swapping its own charge, and the
//! shared projects guests created. Browser twin: the `#charges` of browser/js/net/pair/host/store.js.
const std = @import("std");
const max_path_bytes = @import("request.zig").max_path_bytes;

/// `id\nslot` for any id a route reaches and the longest slot, `variant8`.
const KeyBuf = [max_path_bytes + 1 + "variant8".len]u8;

pub const Charges = struct {
    /// `id\nslot` → bytes; keys owned.
    held: std.StringHashMapUnmanaged(usize) = .empty,
    total: usize = 0,
    /// Ids guests created, keys owned: each holds a place in `caps.maxGuestProjects` until unshared.
    made: std.StringHashMapUnmanaged(void) = .empty,

    pub fn deinit(self: *Charges, gpa: std.mem.Allocator) void {
        var it = self.held.keyIterator();
        while (it.next()) |k| gpa.free(k.*);
        self.held.deinit(gpa);
        var m = self.made.keyIterator();
        while (m.next()) |k| gpa.free(k.*);
        self.made.deinit(gpa);
    }

    pub fn projects(self: *const Charges) usize {
        return self.made.count();
    }

    /// `id` owned, with room for it in `made`, so `addProject` cannot fail.
    pub fn reserveProject(self: *Charges, gpa: std.mem.Allocator, id: []const u8) ![]u8 {
        try self.made.ensureUnusedCapacity(gpa, 1);
        return gpa.dupe(u8, id);
    }

    pub fn addProject(self: *Charges, key: []u8) void {
        self.made.putAssumeCapacity(key, {});
    }

    fn keyOf(buf: []u8, id: []const u8, slot: []const u8) ?[]const u8 {
        return std.fmt.bufPrint(buf, "{s}\n{s}", .{ id, slot }) catch null;
    }

    pub fn current(self: *const Charges, id: []const u8, slot: []const u8) usize {
        var buf: KeyBuf = undefined;
        const k = keyOf(&buf, id, slot) orelse return 0;
        return self.held.get(k) orelse 0;
    }

    /// Whether charging `n` bytes to `id`'s `slot` keeps the total within `cap`.
    pub fn fits(self: *const Charges, id: []const u8, slot: []const u8, n: usize, cap: usize) bool {
        return self.total - self.current(id, slot) + n <= cap;
    }

    /// `id`'s `slot` now holds `n` bytes (0 drops its charge).
    pub fn set(self: *Charges, gpa: std.mem.Allocator, id: []const u8, slot: []const u8, n: usize) !void {
        var buf: KeyBuf = undefined;
        // A key that cannot be formed holds nothing, so dropping its charge is done already.
        const k = keyOf(&buf, id, slot) orelse return if (n == 0) {} else error.OutOfMemory;
        if (self.held.getEntry(k)) |e| {
            self.total = self.total - e.value_ptr.* + n;
            if (n != 0) {
                e.value_ptr.* = n;
                return;
            }
            const owned = e.key_ptr.*;
            self.held.removeByPtr(e.key_ptr);
            gpa.free(owned);
            return;
        }
        if (n == 0) return;
        const owned = try gpa.dupe(u8, k);
        errdefer gpa.free(owned);
        try self.held.put(gpa, owned, n);
        self.total += n;
    }

    /// Every charge of `id` dropped, as an unshare does.
    pub fn dropProject(self: *Charges, gpa: std.mem.Allocator, id: []const u8) void {
        if (self.made.fetchRemove(id)) |kv| gpa.free(kv.key);
        while (true) {
            var it = self.held.iterator();
            const hit = while (it.next()) |e| {
                const k = e.key_ptr.*;
                if (k.len > id.len and std.mem.startsWith(u8, k, id) and k[id.len] == '\n') break e;
            } else return;
            self.total -= hit.value_ptr.*;
            const owned = hit.key_ptr.*;
            self.held.removeByPtr(hit.key_ptr);
            gpa.free(owned);
        }
    }
};

test "a rewrite swaps its own charge and an unshare drops the project's" {
    const a = std.testing.allocator;
    var c: Charges = .{};
    defer c.deinit(a);
    try c.set(a, "p1", "json", 10);
    try c.set(a, "p1", "result", 5);
    try std.testing.expect(c.fits("p1", "json", 15, 20));
    try std.testing.expect(!c.fits("p1", "json", 16, 20));
    try c.set(a, "p1", "json", 3);
    try std.testing.expectEqual(@as(usize, 8), c.total);
    c.dropProject(a, "p1");
    try std.testing.expectEqual(@as(usize, 0), c.total);
    try std.testing.expectEqual(@as(u32, 0), c.held.count());
}

test "an id of caps.maxIdChars four-byte characters is charged like any other" {
    const a = std.testing.allocator;
    var c: Charges = .{};
    defer c.deinit(a);
    const id: []const u8 = &@as([512]u8, @bitCast(@as([128][4]u8, @splat("\u{1F600}".*))));
    try c.set(a, id, "variant8", 7);
    try std.testing.expect(!c.fits(id, "variant8", 8, 7) and c.fits(id, "variant8", 7, 7));
    c.dropProject(a, id);
    try std.testing.expectEqual(@as(usize, 0), c.total);
    try c.set(a, &@as([max_path_bytes + 1]u8, @splat('x')), "json", 0);
}

test "a guest project holds its place until its unshare gives it back, its key freed" {
    const a = std.testing.allocator;
    var c: Charges = .{};
    defer c.deinit(a);
    c.addProject(try c.reserveProject(a, "pp1"));
    c.addProject(try c.reserveProject(a, "pp2"));
    try std.testing.expectEqual(@as(usize, 2), c.projects());
    c.dropProject(a, "pp1");
    try std.testing.expectEqual(@as(usize, 1), c.projects());
    c.dropProject(a, "p9");
    try std.testing.expectEqual(@as(usize, 1), c.projects());
}
