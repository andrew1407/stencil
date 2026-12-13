//! The two input loops: raw-mode editing on a TTY (with its confirmations) and the plain
//! buffered reader for piped input. Both hand each line to dispatch.zig.
const std = @import("std");
const logo = @import("../app/logo.zig");
const line_edit = @import("line_edit/line_edit.zig");
const session_mod = @import("session.zig");
const commands = @import("commands.zig");
const ui = @import("ui.zig");
const attachments = @import("attachments.zig");
const remoteEvents = @import("remoteEvents.zig");
const screen = @import("screen.zig");
const skin = @import("../app/skin.zig");
const netWait = @import("netWait.zig");

const Session = session_mod.Session;
const hooks = @import("hooks.zig");
const dispatch_mod = @import("dispatch.zig");

const dispatch = dispatch_mod.dispatch;
const idleTick = hooks.idleTick;
const IdleCtx = hooks.IdleCtx;
const pollCancel = hooks.pollCancel;
const pendingPaste = hooks.pendingPaste;
const pendingAddPath = hooks.pendingAddPath;
const pendingKeep = hooks.pendingKeep;
const pendingCount = hooks.pendingCount;
const copySelection = hooks.copySelection;
const logoCycle = hooks.logoCycle;
const logoCustom = hooks.logoCustom;

pub const LINE_BUF = 64 * 1024; // piped-input line cap: long crop specs / URLs fit on one line

pub fn runInteractive(gpa: std.mem.Allocator, io: std.Io, session: *Session, ed: *line_edit.Editor, scr: ?*screen.Screen) void {
    var hist = line_edit.History{ .gpa = gpa };
    defer hist.deinit();
    // A deferred plan clearChat confirms through the same TTY keypress prompt /upload uses,
    // and `/llm key` reads through the editor with nothing echoed.
    session.confirm_fn = hooks.editorConfirm;
    session.confirm_ctx = ed;
    session.secret_fn = hooks.editorSecret;
    session.secret_ctx = ed;
    session.secret_tty = true;
    defer {
        session.confirm_fn = null;
        session.confirm_ctx = null;
        session.secret_fn = null;
        session.secret_ctx = null;
        session.secret_tty = false;
    }
    var buf: [line_edit.max_line]u8 = undefined;
    var armed = false; // one Ctrl-C arms exit; a second one in a row confirms it
    var idle_ctx = IdleCtx{ .session = session, .io = io, .screen = scr };
    // Server calls run watched: a Ctrl-C ends one rather than waiting out its deadline.
    const prev_watch = netWait.install(.{ .ctx = ed, .poll = hooks.pollKeep });
    defer _ = netWait.install(prev_watch);
    ed.idle_cb = idleTick;
    ed.idle_ctx = &idle_ctx;
    ed.pending = .{
        .ctx = &idle_ctx,
        .paste = pendingPaste,
        .addPath = pendingAddPath,
        .keep = pendingKeep,
        .count = pendingCount,
    };
    defer ed.pending = null;
    // Ctrl-C during a long call (an LLM turn) cancels it instead of queueing up as a
    // quit-later keystroke — the session polls this while it waits.
    session.cancel_ctx = ed;
    session.cancel_poll = pollCancel;
    defer {
        session.cancel_ctx = null;
        session.cancel_poll = null;
    }
    if (scr != null) {
        ed.logo_cycle_cb = logoCycle;
        ed.logo_custom_cb = logoCustom;
        ed.copy_text_cb = copySelection;
        ed.logo_ctx = &idle_ctx;
    }
    while (true) {
        // A TTY read always blocks, so this is the burst-settled boundary: flush any
        // pending sync upload and surface any concurrent server edits before the prompt.
        remoteEvents.flushSync(session, false);
        _ = remoteEvents.pollEvents(session, io);
        _ = remoteEvents.pollFileLink(session, io);
        switch (ed.readLine(ui.promptStr(session), &buf, &hist, &ui.completions, &armed, "")) {
            .eof => break, // Ctrl-D / closed tty
            .interrupt => { // Ctrl-C: require a second press in a row to leave
                if (armed) break;
                armed = true;
                logo.print("press Ctrl-C again to exit\n", .{});
            },
            .copy => { // Ctrl-Alt-C: copy the image to the clipboard
                if (session.hasImage()) attachments.doCopy(session, io) catch {};
            },
            // Ctrl-Alt-V loads an image from the clipboard, Ctrl-Z takes the last one back: as the commands do.
            .paste => _ = dispatch(session, io, "/paste"),
            .unpaste => _ = dispatch(session, io, "/unpaste"),
            .line => |n| {
                var mb: hooks.MaskBuf = undefined;
                const keyed = hooks.maskOf(buf[0..n], &mb) != null;
                var sbuf: [line_edit.max_line]u8 = undefined;
                const line = recordLine(session, ed, scr, &hist, buf[0..n], &sbuf);
                if (attachments.drainPending(session, line)) continue; // the paste WAS the command
                if (!confirmUpload(ed, session, line)) continue; // guard /upload + /source-upload behind a yes/no prompt
                const done = dispatch(session, io, line);
                if (keyed) { // the typed secret goes with the line
                    std.crypto.secureZero(u8, &buf);
                    std.crypto.secureZero(u8, &sbuf);
                }
                if (done) break;
            },
        }
    }
}

/// What a submitted line leaves behind before it runs — its echo and its history entry — with a
/// secret typed on it masked in both (llm-contract §5, pair-contract §8). Returns the line to run.
pub fn recordLine(session: *Session, ed: *line_edit.Editor, scr: ?*screen.Screen, hist: *line_edit.History, typed: []const u8, sbuf: *[line_edit.max_line]u8) []const u8 {
    var mb: hooks.MaskBuf = undefined;
    const mask = hooks.maskOf(typed, &mb);
    if (mask != null and scr == null) ed.maskCommitted(ui.promptStr(session), typed.len, mask.?.echo);
    if (scr) |s| if (typed.len != 0) echoCommand(session, s, if (mask) |m| m.echo else typed);
    // Images pasted into the line ride it as `[Image #N …]` markers: lift them off before the command
    // is parsed — and before it is remembered, since a recalled marker would name a picture long gone.
    const line = line_edit.stripMarkers(sbuf, typed);
    hist.add(if (mask) |m| m.history else line);
    return line;
}

/// Echo a sent line into the scrollback, a secret word in gold: the full-screen prompt is a
/// fixed row that gets cleared, so without it the output has no visible source.
pub fn echoCommand(session: *Session, s: *screen.Screen, line: []const u8) void {
    screen.beginFrame(s);
    defer screen.endFrame(s);
    s.scrollToBottom(); // sending a line brings a scrolled-up view back to the bottom
    s.skipRevealOnce(); // the echo is what you just typed, not output arriving
    const secret = commands.slashed(line) and skin.isSecret(commands.parseCommand(line).word);
    const gold = if (secret) logo.colorSeq(skin.gold) else "";
    const accent = logo.accentSeq();
    const reset = logo.resetSeq();
    // A known command word wears the accent, as it does in /help; its arguments stay plain.
    if (!secret and isCommandWord(commands.parseCommand(line).word)) {
        const head = std.mem.indexOfAny(u8, line, " \t") orelse line.len;
        logo.print("{s}{s}{s}{s}{s}{s}{s}\n", .{ accent, ui.promptStr(session), reset, accent, line[0..head], reset, line[head..] });
        return;
    }
    logo.print("{s}{s}{s}{s}{s}{s}\n", .{ accent, ui.promptStr(session), reset, gold, line, reset });
}

// A verb, or a word dispatch reads outside the verb table (the transforms and filters).
fn isCommandWord(word: []const u8) bool {
    if (commands.verbOf(word) != null) return true;
    for (ui.completions) |c| if (std.ascii.eqlIgnoreCase(c, word)) return true;
    return false;
}

/// The session's cancel hook: the editor's tty watch, behind an opaque pointer so session.zig
/// keeps knowing nothing about the line editor.

// On a TTY, `/upload <src>` asks a yes/no confirmation before replacing the working image. True to
// proceed (always, for every other command); tests drive `handle` directly and skip the prompt.
fn confirmUpload(ed: *line_edit.Editor, session: *Session, line: []const u8) bool {
    const cmd = commands.parseCommand(line);
    if (cmd.arg.len == 0) return true;
    const verb = commands.verbOf(cmd.word) orelse return true;
    var qbuf: [512]u8 = undefined;
    if (verb == commands.Verb.upload) {
        const q = std.fmt.bufPrint(&qbuf, "Upload {s}?", .{cmd.arg}) catch "Upload this source?";
        if (ed.confirm(q)) return true;
        logo.print("upload cancelled\n", .{});
        return false;
    }
    // A scrape replaces the working image too — but only prompt when there is one to replace.
    if (verb == commands.Verb.source_upload and session.hasImage()) {
        var it = std.mem.tokenizeAny(u8, cmd.arg, " \t");
        const url = it.next() orelse cmd.arg;
        const q = std.fmt.bufPrint(&qbuf, "Replace the current image with a scrape of {s}?", .{url}) catch "Replace the current image with a scrape?";
        if (ed.confirm(q)) return true;
        logo.print("scrape cancelled\n", .{});
        return false;
    }
    return true;
}

pub fn runPiped(io: std.Io, session: *Session) void {
    runPipedFrom(io, session, std.Io.File.stdin());
}

/// `runPiped` over `input`, a pipe a test feeds in place of stdin.
pub fn runPipedFrom(io: std.Io, session: *Session, input: std.Io.File) void {
    var buf: [LINE_BUF]u8 = undefined;
    var stdin = input.readerStreaming(io, &buf);
    const r = &stdin.interface;
    var pc = hooks.PipedConfirm{ .r = r };
    session.confirm_fn = hooks.PipedConfirm.confirm;
    session.confirm_ctx = &pc;
    session.secret_fn = hooks.PipedConfirm.secret;
    session.secret_ctx = &pc;
    defer {
        session.confirm_fn = null;
        session.confirm_ctx = null;
        session.secret_fn = null;
        session.secret_ctx = null;
    }
    while (true) {
        logo.print("{s}", .{ui.promptStr(session)});
        // takeDelimiter consumes the newline, returns the trailing unterminated line at EOF,
        // and null only at true end-of-stream (Ctrl-D / closed pipe).
        const maybe = r.takeDelimiter('\n') catch |e| switch (e) {
            error.StreamTooLong => {
                logo.err("input line too long (max {d} bytes)\n", .{LINE_BUF});
                _ = r.discardDelimiterInclusive('\n') catch {};
                continue;
            },
            error.ReadFailed => break,
        };
        const line = maybe orelse break;
        if (dispatch(session, io, line)) break;
        // Coalesce a piped burst: defer the sync upload while more commands are still
        // buffered, flushing once the reader's buffer drains (the burst has settled).
        remoteEvents.flushSync(session, r.bufferedLen() != 0);
        _ = remoteEvents.pollEvents(session, io);
        if (r.bufferedLen() == 0) _ = remoteEvents.pollFileLink(session, io);
    }
    remoteEvents.flushSync(session, false); // final flush at end-of-stream
    _ = remoteEvents.pollFileLink(session, io);
}
