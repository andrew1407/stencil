//! `/script <text>` and `/script-run <file>` — run a .stc against the loaded image. The
//! console owns a session, not a file, so a `@source` block is reported and skipped: the
//! ops still apply to what is open, which is what the user is looking at.
const std = @import("std");

const core = @import("../../core.zig");
const logo = @import("../../app/logo.zig");
const msg = @import("../../app/messages.zig");
const said = @import("../../app/messages/script.zig");
const pipeline = @import("../../pipeline.zig");
const script_mod = @import("../../script.zig");
const scriptCore = @import("../../script/core.zig");
const ui = @import("../ui.zig");
const Session = @import("../session.zig").Session;
const Log = @import("../session/scriptLog.zig").Log;

const decode = script_mod.decode;
const fit_mod = script_mod.fit;
const script_load = script_mod.load;

/// What the console cannot honour: it owns a session, not files. Reported once per kind
/// rather than skipped in silence (stc-contract §10).
const Skipped = struct {
    save: bool = false,
    frame: bool = false,

    fn note(self: *Skipped, kind: scriptCore.OpKind) void {
        switch (kind) {
            .save => if (!self.save) {
                self.save = true;
                logo.note(said.save_ignored, .{});
            },
            .frame => if (!self.frame) {
                self.frame = true;
                logo.note(said.frame_ignored, .{});
            },
            else => {},
        }
    }
};

const Unresolved = error{Unresolved};

/// Apply the script's ops in order through the run's log, returning how many edits survive. An
/// op whose lengths resolve to nothing, or a layout that cannot be read, stops the run
/// (stc-contract §10: reported, never skipped); `at` is then that op. A `@fit` moves `fit` alone:
/// the caller hands it to the session once the run has held.
fn applyOps(session: *Session, io: std.Io, script: scriptCore.Script, log: *Log, at: *u32, fit: *fit_mod.Fit) !usize {
    const gpa = session.gpa;
    var skipped: Skipped = .{};
    var i: u32 = 0;
    while (i < script.opCount()) : (i += 1) {
        at.* = i;
        const op = script.op(i) orelse continue;
        const view = session.current();
        var buf: scriptCore.ResolveBuf = undefined;
        const edit = decode.decode(script, i, op.kind, @floatFromInt(view.width), @floatFromInt(view.height), &buf) orelse return Unresolved.Unresolved;
        switch (edit) {
            .crop => |rect| try log.record(session, .{ .crop = rect }),
            .filter => |f| {
                const mode = try gpa.dupe(u8, f.mode);
                const tint = gpa.dupe(u8, f.tint) catch |e| {
                    gpa.free(mode);
                    return e;
                };
                try log.record(session, .{ .filter = .{ .mode = mode, .tint = tint } });
            },
            .shape => |line| try log.shape(session, line),
            .layout => |l| try log.record(session, .{ .layout = .{
                .doc = pipeline.loadText(gpa, io, l.src) catch return Unresolved.Unresolved,
                .replace = std.mem.eql(u8, l.mode, "replace"),
            } }),
            .tilt => |t| try log.record(session, .{ .tilt = .{ t.degrees, t.px, t.py } }),
            .rotateLine => |t| try log.record(session, .{ .rotateLine = .{ .n = t.n, .degrees = t.degrees, .at = t.at } }),
            .steps => |n| try log.undo(session, n),
            .fit => |p| fit.* = fit.with(p),
            .none => {},
            else => skipped.note(op.kind),
        }
    }
    try log.finish(session);
    return log.entries.items.len;
}

/// Runs `source` against the session. Returns true when it recorded an edit.
fn runSource(session: *Session, io: std.Io, source: []const u8, label: []const u8) bool {
    var script = scriptCore.Script.parse(source) catch {
        logo.err(said.unreadable, .{});
        return false;
    };
    defer script.deinit();

    if (script_load.reportDiagnostics(script, label)) return false;
    if (!session.hasImage()) {
        ui.noImage();
        return false;
    }

    var b: u32 = 0;
    while (b < script.blockCount()) : (b += 1) {
        const block = script.block(b) orelse continue;
        if (block.kind != .project) {
            logo.note(said.source_ignored, .{});
            break;
        }
    }

    // One state for the whole run, so `/undo` takes the script back in one step.
    session.run_floor = session.cursor;
    defer session.run_floor = null;
    var log = Log{ .gpa = session.gpa };
    defer log.deinit();
    var at: u32 = 0;
    var fit: fit_mod.Fit = .{ .mode = session.page_fit, .anchor = session.page_anchor };
    const applied = applyOps(session, io, script, &log, &at, &fit) catch |e| {
        // All or nothing: what the run recorded goes, and the op that stopped it is named.
        session.cursor = session.run_floor.?;
        session.dropAfterCursor();
        session.rebuild() catch {};
        const kind = if (script.op(at)) |op| decode.wordOf(op.kind) else "?";
        switch (e) {
            error.Unresolved => logo.err(said.op_unresolved, .{ at + 1, kind }),
            error.NoSuchLine => logo.err(said.no_such_line, .{ at + 1, @as(i64, @intFromFloat(script.opNum(at, 0) orelse 0)) }),
            else => logo.err(said.failed, .{}),
        }
        return false;
    };
    const refit = !std.mem.eql(u8, fit.mode, session.page_fit) or !std.mem.eql(u8, fit.anchor, session.page_anchor);
    if (refit) {
        session.page_fit = fit.mode;
        session.page_anchor = fit.anchor;
        const place = core.pageFit.isPlace(fit.mode);
        logo.print(msg.fit_set, .{ fit.mode, if (place) " at " else "", if (place) fit.anchor else "" });
    }
    if (applied == 0 and !refit) {
        logo.print(said.no_edits, .{});
        return false;
    }
    ui.redraw(session);
    return true;
}

/// `/script <text…>` — the script itself on the command line; `;` separates statements.
pub fn doScript(session: *Session, io: std.Io, arg: []const u8) bool {
    if (std.mem.trim(u8, arg, " \t").len == 0) {
        logo.print(said.usage, .{});
        return false;
    }
    return runSource(session, io, arg, "<console>");
}

/// `/script-run <file.stc>` — the same, read from a file.
pub fn doScriptRun(session: *Session, io: std.Io, arg: []const u8) bool {
    const path = std.mem.trim(u8, arg, " \t");
    if (path.len == 0) {
        logo.print(said.run_needs_path, .{});
        return false;
    }
    const source = script_load.readScript(session.gpa, io, path) catch {
        logo.err(said.unreadable, .{});
        return false;
    };
    defer session.gpa.free(source);
    return runSource(session, io, source, path);
}
