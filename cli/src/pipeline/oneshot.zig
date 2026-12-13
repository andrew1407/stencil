//! The one-shot composition `stencil <flags>` runs: acquire the source, transform it,
//! encode it, and — when --remote-update / --remote ask for it — deliver the result to a
//! server project.
const std = @import("std");

const image = @import("../media/image.zig");
const layout_mod = @import("../media/layout.zig");
const net = @import("../net.zig");
const server = @import("../server/client.zig");
const args = @import("../args.zig");
const report = @import("../report/report.zig");
const page_mod = @import("../media/page.zig");
const sources = @import("sources.zig");
const steps_mod = @import("steps.zig");
const output = @import("output.zig");
const thumbnail = @import("../media/thumbnail.zig");

/// The server-delivery lines mcp and bot parse (common/fixtures/cli/outcome.json `remotes`).
pub const line = struct {
    pub const updated_result = "updated server result for project {s} ({d}x{d})\n";
    pub const created_project = "created server project \"{s}\" ({s})\n";
};

const acquireInput = steps_mod.acquireInput;
const acquireBlank = sources.acquireBlank;
const resolveCropSpec = steps_mod.resolveCropSpec;
const cropInPlace = steps_mod.cropInPlace;
const applyRotateBy = steps_mod.applyRotateBy;
const applyMirror = steps_mod.applyMirror;
const applyFilterMode = steps_mod.applyFilterMode;
const drawLayoutDoc = steps_mod.drawLayoutDoc;
const writeOutputLabeled = output.writeOutputLabeled;

/// The credential `url` is dialled with: `--token`, an invite link's own, then the environment's
/// (never the unscoped one for a run whose server a launch link chose).
fn tokenFor(opts: args.Options, url: []const u8) ?[]const u8 {
    const single = if (opts.server_from_link) null else opts.env_tokens.single;
    return server.tokenFor(opts.token, opts.env_tokens.per_origin, single, url);
}

pub fn run(gpa: std.mem.Allocator, io: std.Io, opts: args.Options) !void {
    // The output format falls back to the input's, which its name already says (png otherwise).
    if (opts.no_clobber and opts.output != null) {
        const named = if (opts.server == null) opts.input else null;
        const fmt = (if (named) |i| image.formatOfPath(i) else null) orelse .png;
        try output.refuseClobber(gpa, io, opts.output.?, fmt, false);
    }

    // 1) Acquire the source as an owned RGBA8 buffer, and note the format to fall back
    //    to when the output path lacks an extension.
    var img: image.Rgba8 = undefined;
    var default_fmt: image.Format = .png;

    // --server makes -i refer to a server PROJECT (fetched as the source) rather than
    // a local path; with --remote-update the result is written back to it.
    var fetch_client: ?server.Client = null;
    defer if (fetch_client) |*c| c.deinit();
    var fetched_id: ?[]u8 = null;
    defer if (fetched_id) |id| gpa.free(id);

    if (opts.server) |url| {
        const name = opts.input orelse {
            report.err("--server needs -i <server project name>\n", .{});
            return error.NoSource;
        };
        fetch_client = server.connect(gpa, io, url, tokenFor(opts, url)) catch |e| {
            server.printConnectError(url, e);
            return e;
        };
        const id = (fetch_client.?.findProjectIdByName(name) catch |e| {
            report.err("server lookup failed ({s})\n", .{@errorName(e)});
            return e;
        }) orelse {
            report.err("no server project named \"{s}\"\n", .{name});
            return error.NoSource;
        };
        fetched_id = id;
        const orig = try fetch_client.?.downloadFile(id, "original");
        defer gpa.free(orig);
        img = image.decode(gpa, orig) catch |e| {
            report.err("could not decode server image ({s})\n", .{@errorName(e)});
            return e;
        };
    } else if (opts.blank) |blank| {
        img = try acquireBlank(gpa, blank);
    } else if (opts.input) |input| {
        const src = try acquireInput(gpa, io, input, opts.frame);
        img = src.img;
        default_fmt = src.default_fmt;
        gpa.free(src.bytes); // one-shot raster path doesn't bundle a project — source bytes unneeded
    } else {
        report.err("no source — pass --input <path|url> or --blank [format] [w h] [color]\n", .{});
        return error.NoSource;
    }
    defer img.deinit(gpa);

    // For --remote (push a NEW project), keep the pre-edit original bytes + dims.
    var original_bytes: ?[]u8 = null;
    defer if (original_bytes) |b| gpa.free(b);
    const orig_w: usize = img.width;
    const orig_h: usize = img.height;
    if (opts.remote != null) original_bytes = try image.encode(gpa, img, default_fmt);

    // Crop, mirror, then rotate by N quarter-turns. --layout-frame source records each as a frame-mapping
    // step, so step 3 can re-map the layout's SOURCE-frame points (llm-contract.md §1).
    var steps_buf: [3]layout_mod.FrameStep = undefined;
    var n_steps: usize = 0;
    if (opts.crop) |spec| {
        const rect = resolveCropSpec(img.width, img.height, spec, opts.landscape) orelse return error.BadCrop;
        try cropInPlace(gpa, &img, rect);
        steps_buf[n_steps] = .{ .crop = .{ .x = @floatFromInt(rect.x), .y = @floatFromInt(rect.y) } };
        n_steps += 1;
    }
    if (opts.flip) {
        steps_buf[n_steps] = .{ .mirror = .{ .w = @floatFromInt(img.width) } };
        n_steps += 1;
        try applyMirror(gpa, &img);
    }
    if (@mod(opts.rotate, 4) != 0) {
        // Record the PRE-rotate (post-crop) dims the point mapping turns within.
        steps_buf[n_steps] = .{ .rotate = .{ .quarters = opts.rotate, .w = @floatFromInt(img.width), .h = @floatFromInt(img.height) } };
        n_steps += 1;
        try applyRotateBy(gpa, &img, opts.rotate);
    }

    // 3) Layout: load + parse it now, still undrawn, so the optional filter + page pick it
    //    carries are known before step 4 touches a pixel.
    var doc: ?layout_mod.Layout = null;
    defer if (doc) |*d| d.deinit();
    if (opts.layout) |src| doc = try steps_mod.loadLayoutDoc(gpa, io, src);

    // 4) Filter — explicit --filter overrides the layout's filter. It runs on the picture
    //    alone; step 5 then draws the lines over it in their own colours.
    if (opts.filter orelse (if (doc) |*d| d.filter else null)) |f| applyFilterMode(gpa, &img, f);

    // 5) Draw the layout's lines on top of the filtered picture.
    if (doc) |*d| {
        const steps: ?[]const layout_mod.FrameStep = if (opts.layout_frame == .source) steps_buf[0..n_steps] else null;
        try drawLayoutDoc(gpa, &img, d, steps);
    }

    // 6) Encode + write locally.
    const out = opts.output orelse {
        report.err("no output path given\n", .{});
        return error.NoOutput;
    };
    if (opts.confine_output) try output.refuseEscape(gpa, io, out, default_fmt);
    const page_label = try wroteLabel(gpa, opts, if (doc) |*d| d else null, img);
    defer gpa.free(page_label);
    // --thumbnail is the last step before encode; the page label keeps the full-size orientation.
    if (opts.thumbnail) |side| try thumbnail.shrink(gpa, &img, side);
    try writeOutputLabeled(gpa, io, img, out, default_fmt, page_label);

    // 7) Server result delivery.
    try deliverToServer(gpa, io, opts, img, default_fmt, if (fetch_client) |*c| c else null, fetched_id, original_bytes, orig_w, orig_h);
}

/// The page the `wrote` line reports follows the effective page state: an applied layout's
/// pageSize (custom cm dims included), else a blank's picked format, else A4; --page-fit wins.
fn wroteLabel(gpa: std.mem.Allocator, opts: args.Options, doc: ?*const layout_mod.Layout, img: image.Rgba8) ![]u8 {
    const name = page_mod.effectivePageName(if (doc) |d| d.page_size else null, if (opts.blank) |b| b.page else null);
    const fit = page_mod.effectiveFit(opts.page_fit, if (doc) |d| d.page_fit else null);
    const cw = if (doc) |d| d.custom_page_w else 0;
    const ch = if (doc) |d| d.custom_page_h else 0;
    return page_mod.pageLabelAlloc(gpa, name, cw, ch, img.width, img.height, fit);
}

/// Push the result (and, for a new project, the original) to a server when the
/// --remote-update / --remote flags ask for it.
pub fn deliverToServer(
    gpa: std.mem.Allocator,
    io: std.Io,
    opts: args.Options,
    img: image.Rgba8,
    fmt: image.Format,
    fetch_client: ?*server.Client, // the caller's: a re-mint during the upload swaps its token
    fetched_id: ?[]u8,
    original_bytes: ?[]u8,
    orig_w: usize,
    orig_h: usize,
) !void {
    // Mode A: write the result back into the fetched server project.
    if (opts.remote_update) {
        if (fetch_client == null or fetched_id == null) {
            report.err("--remote-update needs --server <url> -i <project>\n", .{});
            return error.NoRemote;
        }
        const c = fetch_client.?;
        const result = try image.encode(gpa, img, fmt);
        defer gpa.free(result);
        try c.uploadFile(fetched_id.?, "result", result, fmt.ext(), img.width, img.height);
        report.print(line.updated_result, .{ fetched_id.?, img.width, img.height });
    }

    // Mode B: create a NEW project on --remote and upload original + result.
    if (opts.remote) |rurl| {
        var c = server.connect(gpa, io, rurl, tokenFor(opts, rurl)) catch |e| {
            server.printConnectError(rurl, e);
            return e;
        };
        defer c.deinit();
        const name = opts.remote_name orelse baseName(opts.input orelse "image");
        const source = if (opts.input != null and net.isUrl(opts.input.?)) opts.input.? else "";
        const id = try c.createProject(name, source);
        defer gpa.free(id);
        if (original_bytes) |ob| try c.uploadFile(id, "original", ob, fmt.ext(), orig_w, orig_h);
        const result = try image.encode(gpa, img, fmt);
        defer gpa.free(result);
        try c.uploadFile(id, "result", result, fmt.ext(), img.width, img.height);
        report.print(line.created_project, .{ name, id });
    }
}

/// Last path component without its extension (for the default --remote project name).
fn baseName(path: []const u8) []const u8 {
    const slash = std.mem.lastIndexOfAny(u8, path, "/\\");
    const base = if (slash) |s| path[s + 1 ..] else path;
    const dot = std.mem.lastIndexOfScalar(u8, base, '.');
    return if (dot) |d| base[0..d] else base;
}

test {
    _ = thumbnail;
}

// steps (each usable standalone by console.zig)
