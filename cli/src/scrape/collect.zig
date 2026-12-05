//! Which candidates a scrape writes, and the bodies already fetched for them. Without a dimension
//! filter only the window is fetched; with one, candidates are measured a pool's width at a time
//! until the window is full, and only the window's bodies are kept.
const std = @import("std");
const Deps = @import("deps.zig").Deps;
const fetchPool = @import("../net/fetchPool.zig");
const sanitize = @import("../safety/sanitize.zig");
const windowing = @import("window.zig");
const sniffer = @import("../imageHeader/sniff.zig");
const filters = @import("filter.zig");
const Media = filters.Media;
const Sniff = sniffer.Sniff;

/// A candidate ready to write. `bytes == null` means it could not be measured: it keeps its window
/// slot (unknown size passes the filter, as in pystencil) and the write loop fetches it.
pub const Ready = struct { media: Media, bytes: ?[]const u8, dims: ?Sniff };

pub const Bounds = struct {
    min_w: ?u32 = null,
    max_w: ?u32 = null,
    min_h: ?u32 = null,
    max_h: ?u32 = null,

    pub fn active(b: Bounds) bool {
        return b.min_w != null or b.max_w != null or b.min_h != null or b.max_h != null;
    }
};

pub const Plan = struct { host: []const u8, group: u32, count: ?u32, bounds: Bounds };

/// What a run writes; `ready`'s bodies live in `batches` until `deinit`.
pub const Collected = struct {
    ready: std.ArrayList(Ready) = .empty,
    batches: std.ArrayList(fetchPool.Batch) = .empty,

    pub fn deinit(self: *Collected) void {
        for (self.batches.items) |*b| b.deinit();
    }
};

/// Fill `out` (whose lists live in `arena`) from `candidates`, in page order.
pub fn collect(gpa: std.mem.Allocator, arena: std.mem.Allocator, io: std.Io, deps: Deps, candidates: []Media, plan: Plan, out: *Collected) !void {
    if (!plan.bounds.active()) {
        const win = windowing.window(Media, candidates, plan.group, plan.count);
        const jobs = try jobsFor(arena, win, plan.host);
        try out.batches.ensureUnusedCapacity(arena, 1);
        out.batches.appendAssumeCapacity(try fetchPool.fetchAll(gpa, io, deps.ctx, deps.fetchFn, jobs));
        const results = out.batches.items[out.batches.items.len - 1].results;
        try out.ready.ensureUnusedCapacity(arena, win.len);
        for (win, results) |m, got| {
            const bytes = got.bytes orelse {
                var ub: sanitize.UrlBuf = undefined;
                deps.err(arena, "could not fetch {s} ({s})\n", .{ sanitize.shownUrl(&ub, m.url), @errorName(got.err.?) });
                continue;
            };
            out.ready.appendAssumeCapacity(.{ .media = m, .bytes = bytes, .dims = sniffer.sniff(bytes) });
        }
        return;
    }
    const lo, const hi = windowing.bounds(plan.group, plan.count);
    var passed: std.ArrayList(Ready) = .empty;
    const step = fetchPool.max_workers;
    var at: usize = 0;
    while (at < candidates.len and (hi == null or passed.items.len < hi.?)) : (at += step) {
        const chunk = candidates[at..@min(at + step, candidates.len)];
        try out.batches.ensureUnusedCapacity(arena, 1);
        try passed.ensureUnusedCapacity(arena, chunk.len);
        const jobs = try jobsFor(arena, chunk, plan.host);
        var batch = try fetchPool.fetchAll(gpa, io, deps.ctx, deps.fetchFn, jobs);
        var kept = false;
        for (chunk, batch.results) |m, got| {
            if (hi) |h| if (passed.items.len >= h) break;
            // A measurement failure is silent (pystencil's best-effort _measure_item).
            const bytes = got.bytes orelse {
                passed.appendAssumeCapacity(.{ .media = m, .bytes = null, .dims = null });
                continue;
            };
            const dims = sniffer.sniff(bytes);
            const b = plan.bounds;
            if (!filters.dimensionPass(dims, b.min_w, b.max_w, b.min_h, b.max_h)) continue;
            const slot = passed.items.len;
            const won = slot >= lo and (hi == null or slot < hi.?);
            kept = kept or won;
            passed.appendAssumeCapacity(.{ .media = m, .bytes = if (won) bytes else null, .dims = dims });
        }
        if (kept) out.batches.appendAssumeCapacity(batch) else batch.deinit();
    }
    try out.ready.appendSlice(arena, windowing.window(Ready, passed.items, plan.group, plan.count));
}

/// Page-content URLs: loopback is allowed only on the host the user named.
fn jobsFor(arena: std.mem.Allocator, ms: []const Media, host: []const u8) ![]fetchPool.Job {
    const jobs = try arena.alloc(fetchPool.Job, ms.len);
    for (ms, jobs) |m, *j| j.* = .{ .url = m.url, .strict = windowing.subStrict(m.url, host) };
    return jobs;
}
