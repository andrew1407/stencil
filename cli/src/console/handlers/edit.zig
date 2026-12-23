//! The undoable transforms — crop, rotate, flip, filter, apply-layout — behind `/exec` and the
//! bare verbs. Each updates the session's STRUCTURED edit state and rebuilds the derived
//! view, so the exact edit serializes to a browser-compatible layout.
const std = @import("std");
const pipeline = @import("../../pipeline.zig");
const logo = @import("../../app/logo.zig");
const core = @import("../../core.zig");
const commands = @import("../commands.zig");
const layout_mod = @import("../../media/layout.zig");
const layoutJson = @import("../session/layoutJson.zig");
const orient = @import("../../params/orient.zig");
const msg = @import("../../app/messages.zig");
const ui = @import("../ui.zig");
const Session = @import("../session.zig").Session;
const Action = @import("../commands.zig").Action;

// Transforms (crop / rotate / flip / filter / layout, all undoable) update the session's STRUCTURED edit
// state, so the exact edit serializes to a browser-compatible layout and shows live in GUI editors.

/// Map a /filter argument ("bw"|"sepia"|"invert"|"contour"|"none"|<colour>) onto the layout filter
/// and apply it; the named modes are checked before the colour fallback. False for an unknown one.
pub fn applyFilterArg(session: *Session, arg: []const u8) bool {
    if (std.ascii.eqlIgnoreCase(arg, "bw")) {
        session.setFilter("bw", "") catch {};
    } else if (std.ascii.eqlIgnoreCase(arg, "sepia")) {
        session.setFilter("sepia", "") catch {};
    } else if (std.ascii.eqlIgnoreCase(arg, "invert")) {
        session.setFilter("invert", "") catch {};
    } else if (std.ascii.eqlIgnoreCase(arg, "contour")) {
        session.setFilter("contour", "") catch {};
    } else if (std.ascii.eqlIgnoreCase(arg, "none")) {
        session.setFilter("none", "") catch {};
    } else if (core.parseColor(core.zstr(arg) orelse "")) |col| {
        var buf: [8]u8 = undefined;
        const hex = std.fmt.bufPrint(&buf, "#{x:0>2}{x:0>2}{x:0>2}", .{ col.r, col.g, col.b }) catch "#000000";
        session.setFilter("custom", hex) catch {};
    } else {
        return false;
    }
    return true;
}

/// `/exec <action> <args>` — run a transform by name; a bare `/exec` lists the action words.
/// Returns true when the action really edited the image (see runAction).
pub fn doExec(session: *Session, io: std.Io, arg: []const u8) bool {
    if (std.mem.trim(u8, arg, " \t").len == 0) {
        logo.print(msg.exec_usage, .{});
        return false;
    }
    return runAction(session, io, commands.parseAction(arg));
}

/// Run one transform. True only when a new edit state was actually recorded — the usage, no-image,
/// bad-argument and full-turn paths mutate nothing, so the caller queues no sync upload for them.
pub fn runAction(session: *Session, io: std.Io, action: Action) bool {
    // A bare transform lists its variants / usage instead of acting (no image needed) — so
    // `/crop` never silently records a full-image crop and `/filter` shows what it takes.
    if (action.arg.len == 0 and action.kind != .flip) switch (action.kind) {
        .crop => {
            logo.print(msg.crop_usage, .{});
            logo.print(msg.crop_usage_example, .{});
            return false;
        },
        .rotate => {
            logo.print(msg.rotate_usage, .{});
            return false;
        },
        .tilt => return usage(msg.tilt_usage),
        .rotate_line => return usage(msg.rotate_line_usage),
        .flip => unreachable,
        .filter => {
            ui.listFilters();
            return false;
        },
        .layout => {
            logo.err(msg.apply_needs_path, .{});
            return false;
        },
    };
    if (!session.hasImage()) {
        ui.noImage();
        return false;
    }
    switch (action.kind) {
        .crop => {
            var landscape = false;
            const spec = commands.stripLandscape(session.gpa, action.arg, &landscape) catch return false;
            defer session.gpa.free(spec);
            const cur = session.current();
            const rect = pipeline.resolveCropSpec(cur.width, cur.height, spec, landscape) orelse return false;
            session.applyCrop(rect) catch return false;
            ui.ack(session, "cropped");
        },
        .rotate => {
            const n = std.fmt.parseInt(i32, action.arg, 10) catch {
                logo.err(msg.rotate_needs_int, .{});
                return false;
            };
            if (@mod(n, 4) == 0) {
                logo.print(msg.rotate_full_turn, .{n});
                return false;
            }
            session.applyRotate(n) catch return false;
            ui.ack(session, "rotated");
        },
        .tilt => return applyTiltArg(session, action.arg),
        .rotate_line => return applyRotateLineArg(session, action.arg),
        .flip => {
            session.applyFlip() catch return false;
            ui.ack(session, "flipped");
        },
        .filter => {
            if (!applyFilterArg(session, action.arg)) {
                logo.err(msg.unknown_filter, .{action.arg});
                return false;
            }
            ui.ack(session, action.arg);
        },
        .layout => return applyLayoutArg(session, io, action.arg),
    }
    return true;
}

/// `apply <src> [combine|replace]` — combine (append) stays the default; the GUI editors offer
/// the same choice as a Combine/Replace prompt.
fn applyLayoutArg(session: *Session, io: std.Io, arg: []const u8) bool {
    var src = std.mem.trim(u8, arg, " \t");
    var replace = false;
    if (std.mem.lastIndexOfScalar(u8, src, ' ')) |i| {
        const tail = std.mem.trim(u8, src[i + 1 ..], " \t");
        if (std.ascii.eqlIgnoreCase(tail, "replace") or std.ascii.eqlIgnoreCase(tail, "combine")) {
            replace = std.ascii.eqlIgnoreCase(tail, "replace");
            src = std.mem.trim(u8, src[0..i], " \t");
        }
    }
    const bytes = pipeline.loadText(session.gpa, io, src) catch return false; // msg printed
    defer session.gpa.free(bytes);
    var parsed: ?layout_mod.Layout = layout_mod.parse(session.gpa, bytes) catch null;
    defer if (parsed) |*L| L.deinit();
    if (parsed) |L| if (L.bad_line) |bad| {
        var buf: [96]u8 = undefined;
        logo.err(msg.layout_refused, .{ src, bad.describe(&buf) });
        return false;
    };
    if (replace) {
        session.setLines(bytes) catch return false;
    } else {
        session.addLines(bytes) catch return false;
    }
    // Adopt the layout file's embedded filter, if any; the lines stand even when it is unreadable.
    if (parsed) |L| if (L.filter) |f| {
        _ = applyFilterArg(session, f);
    };
    ui.ack(session, if (replace) "drawn (replaced)" else "drawn");
    return true;
}

/// `/tilt <degrees> [x y]`: about the view pixel (x, y), the centre when absent. True when a
/// state was recorded; an edge that stops the angle says so in the reply.
pub fn applyTiltArg(session: *Session, arg: []const u8) bool {
    var nums: [3]f64 = undefined;
    const n = numbersIn(arg, &nums) orelse return usage(msg.tilt_usage);
    if ((n != 1 and n != 3) or @abs(nums[0]) > 360) return usage(msg.tilt_usage);
    const at: ?[2]f64 = if (n == 3) .{ nums[1], nums[2] } else null;
    const applied = session.applyTilt(nums[0], at) catch return false;
    var buf: [64]u8 = undefined;
    const reply = tiltReply(&buf, nums[0], applied);
    if (applied == 0) {
        logo.print("{s}\n", .{reply});
        return false;
    }
    ui.ack(session, reply);
    return true;
}

/// `tilted <deg>°`, or the degrees applied to two places when the edge stopped it short.
pub fn tiltReply(buf: []u8, asked: f64, applied: f64) []const u8 {
    const off = @mod(applied - asked + 540, 360) - 180;
    if (@abs(off) < 1e-6) return std.fmt.bufPrint(buf, "tilted {d}°", .{asked}) catch "tilted";
    return std.fmt.bufPrint(buf, "tilted {d}° (stopped at the edge)", .{@round(applied * 100) / 100}) catch "tilted";
}

/// `/rotate-line <n> <degrees> [x y]`: line `n` (1 the first, -1 the last) alone, about its own centre
/// or the view pixel (x, y). True when a state was recorded.
fn applyRotateLineArg(session: *Session, arg: []const u8) bool {
    var nums: [4]f64 = undefined;
    const count = numbersIn(arg, &nums) orelse return usage(msg.rotate_line_usage);
    if (count != 2 and count != 4) return usage(msg.rotate_line_usage);
    const is_line = nums[0] != 0 and @trunc(nums[0]) == nums[0] and @abs(nums[0]) <= 1e6;
    if (!is_line or @abs(nums[1]) > 360) return usage(msg.rotate_line_usage);
    const n: i64 = @intFromFloat(nums[0]);
    const applied = session.applyRotateLine(n, nums[1], if (count == 4) nums[2..4].* else null) catch |e| {
        if (e == error.NoSuchLine) logo.err(msg.no_such_line, .{ n, layoutJson.lineCount(session.gpa, session.state().lines()) });
        return false;
    };
    var buf: [96]u8 = undefined;
    const reply = rotateLineReply(&buf, n, nums[1], applied);
    if (applied != 0) ui.ack(session, reply) else logo.print("{s}\n", .{reply});
    return applied != 0;
}

/// What `/rotate-line` answers: the degrees asked for, or those the edge let through.
fn rotateLineReply(buf: []u8, n: i64, asked: f64, applied: f64) []const u8 {
    if (@abs(applied - asked) < 1e-6) return std.fmt.bufPrint(buf, "rotated line {d} by {d}°", .{ n, asked }) catch "rotated";
    return std.fmt.bufPrint(buf, "rotated line {d} by {d}° (stopped at the edge)", .{ n, @round(applied * 100) / 100 }) catch "rotated";
}

/// The whitespace-split numbers of `arg`, or null for a word that is none or one more than `out` holds.
fn numbersIn(arg: []const u8, out: []f64) ?usize {
    var n: usize = 0;
    var it = std.mem.tokenizeAny(u8, arg, " \t");
    while (it.next()) |tok| : (n += 1) {
        if (n == out.len) return null;
        out[n] = orient.number(tok) orelse return null;
    }
    return n;
}

fn usage(comptime text: []const u8) bool {
    logo.err(text, .{});
    return false;
}
