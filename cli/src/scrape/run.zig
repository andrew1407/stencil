//! Scrape mode end to end: fetch the page, extract, filter, window, download and write.
//! Everything it touches outside the pure helpers goes through the injected `Deps`, which is
//! why the whole loop is tested offline with no network and no disk.
const std = @import("std");
const seam = @import("deps.zig");
const Deps = seam.Deps;
const realFetch = seam.realFetch;
const realEmit = seam.realEmit;
const realMkdir = seam.realMkdir;
const realWrite = seam.realWrite;
const net = @import("../net.zig");
const pipeline = @import("../pipeline.zig");
const args = @import("../args.zig");
const confine = @import("../safety/confine.zig");
const sanitize = @import("../safety/sanitize.zig");
const gather = @import("collect.zig");
const windowing = @import("window.zig");
const urls = @import("urls.zig");
const sniffer = @import("../imageHeader/sniff.zig");
const page = @import("html.zig");
const filters = @import("filter.zig");
const Media = filters.Media;

/// The §3 stderr lines mcp and bot parse; common/fixtures/cli/scrape.json holds their shapes.
pub const line = struct {
    pub const start = "scraping {s}…\n";
    pub const wrote_sized = "wrote {s} ({d}x{d} px · source {s})\n";
    pub const wrote = "wrote {s} (source {s})\n";
    pub const no_media = "no media matched at {s}\n";
    pub const summary = "scraped {d} file(s) from {s} into {s}\n";
};
const NameMatcher = filters.NameMatcher;
const categoryPass = filters.categoryPass;
const formatPass = filters.formatPass;
const max_name_pattern = filters.max_name_pattern;
const parseMedia = page.parseMedia;
const sniff = sniffer.sniff;
const deriveName = urls.deriveName;
const joinPath = urls.joinPath;
const boundOpt = windowing.boundOpt;
const effectiveCount = windowing.effectiveCount;
const subStrict = windowing.subStrict;
const formatFor = windowing.formatFor;

const MAX_HTML = 32 << 20; // sanity cap on a scraped page (fetch itself is unbounded)

/// Scrape `opts.source_site`, filter, download the matching window into `opts.output`, and print the §3
/// stderr lines. Per-item fetch failures are non-fatal; zero files written is a hard error (exit 1).
pub fn run(gpa: std.mem.Allocator, io: std.Io, opts: args.Options) !void {
    var unused: u8 = 0;
    const deps = Deps{
        .ctx = @ptrCast(&unused),
        .fetchFn = realFetch,
        .emitFn = realEmit,
        .mkdirFn = realMkdir,
        .writeFn = realWrite,
    };
    return runImpl(gpa, io, opts, deps);
}

pub fn runImpl(gpa: std.mem.Allocator, io: std.Io, opts: args.Options, deps: Deps) !void {
    var arena_state = std.heap.ArenaAllocator.init(gpa);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const site = opts.source_site.?;
    const host_raw = net.hostOf(site) orelse {
        var ub: sanitize.UrlBuf = undefined;
        deps.err(arena, "could not parse a host from URL '{s}'\n", .{sanitize.shownUrl(&ub, site)});
        return error.BadSourceUrl;
    };
    const dir = opts.output orelse ".";
    if (pipeline.hasParentTraversal(dir) or (opts.confine_output and confine.escapes(io, std.Io.Dir.cwd(), dir))) {
        deps.err(arena, "refusing to write to a path that escapes the working directory: '{s}'\n", .{dir});
        return error.UnsafeOutputPath;
    }

    // Lowercase the host LOCALLY for the output lines only (parity with pystencil's
    // urlparse().hostname, which is already lowercase); net.hostOf stays case-preserving.
    const host = try std.ascii.allocLowerString(arena, host_raw);

    // Compile the optional --source-name regex before any I/O so a bad pattern fails fast.
    var name_matcher = NameMatcher.init(opts.source_name, arena) catch |e| {
        if (e == error.NamePatternTooLong) {
            deps.err(arena, "--source-name pattern is too long (max {d} characters)\n", .{max_name_pattern});
        } else deps.err(arena, "invalid --source-name regex '{s}'\n", .{opts.source_name.?});
        return e;
    };
    defer name_matcher.deinit();

    // Announce the scrape up front: the page fetch and the downloads take a while. It carries none of the
    // parsed prefixes (`wrote `/`scraped `/`error:`), so the mcp and bot adapters ignore it.
    var sb: [2048]u8 = undefined;
    const shown_site = sanitize.shownLine(&sb, site);
    deps.emit(arena, line.start, .{shown_site});

    const html = try deps.fetch(arena, io, site, false); // net prints its own error on failure
    if (html.len > MAX_HTML) {
        deps.err(arena, "scraped page too large ({d} bytes)\n", .{html.len});
        return error.PageTooLarge;
    }

    const medias = try parseMedia(arena, html, site);

    const filter = opts.source_filter orelse "all";
    const formats = opts.source_format orelse "all";
    var candidates: std.ArrayList(Media) = .empty;
    for (medias) |m| {
        if (categoryPass(m, filter) and formatPass(m, formats) and name_matcher.matches(m.url, arena))
            try candidates.append(arena, m);
    }
    var got: gather.Collected = .{};
    defer got.deinit();
    try gather.collect(gpa, arena, io, deps, candidates.items, .{
        .host = host,
        .group = opts.group,
        .count = effectiveCount(opts.source_count),
        .bounds = .{
            .min_w = boundOpt(opts.source_min_width),
            .max_w = boundOpt(opts.source_max_width),
            .min_h = boundOpt(opts.source_min_height),
            .max_h = boundOpt(opts.source_max_height),
        },
    }, &got);
    const ready = got.ready;

    if (ready.items.len != 0 and !std.mem.eql(u8, dir, ".")) {
        deps.mkdir(io, dir) catch |e| {
            deps.err(arena, "could not create output directory '{s}' ({s})\n", .{ dir, @errorName(e) });
            return e;
        };
    }

    var used = std.StringHashMap(void).init(gpa);
    defer used.deinit();
    var written: usize = 0;
    for (ready.items, 0..) |it, idx| {
        // Re-fetch items with no body yet (bytes == null); a failure here is the non-fatal
        // per-item error, matching pystencil's download pass.
        var dims = it.dims;
        const bytes = it.bytes orelse blk: {
            const b = deps.fetch(arena, io, it.media.url, subStrict(it.media.url, host)) catch |e| {
                var ub: sanitize.UrlBuf = undefined;
                deps.err(arena, "could not fetch {s} ({s})\n", .{ sanitize.shownUrl(&ub, it.media.url), @errorName(e) });
                continue;
            };
            dims = sniff(b);
            break :blk b;
        };
        var fbuf: [16]u8 = undefined;
        const ext = formatFor(&fbuf, it.media, dims);
        var name = try deriveName(arena, it.media.url, ext, idx);
        if (used.contains(name)) name = try arena.print("source-{d}.{s}", .{ idx, ext });
        try used.put(name, {});
        if (pipeline.hasParentTraversal(name)) continue; // sanitized names never do; belt-and-braces
        const path = try joinPath(arena, dir, name);
        if (opts.confine_output and confine.escapesThroughLink(io, std.Io.Dir.cwd(), path)) {
            deps.err(arena, "--confine-output: refusing to write through a link out of the working directory: '{s}'\n", .{path});
            continue;
        }
        deps.write(io, path, bytes) catch |e| {
            deps.err(arena, "could not write {s} ({s})\n", .{ path, @errorName(e) });
            continue;
        };
        if (dims) |d| {
            deps.emit(arena, line.wrote_sized, .{ path, d.width, d.height, host });
        } else {
            deps.emit(arena, line.wrote, .{ path, host });
        }
        written += 1;
    }

    if (written == 0) {
        deps.err(arena, line.no_media, .{shown_site});
        return error.NoMediaMatched;
    }
    deps.emit(arena, line.summary, .{ written, host, dir });
}
