//! The callbacks the line editor and the pinned logo drive: the idle poll that surfaces a
//! peer's change while the user sits at the prompt, the logo's click/double-click accent
//! changes, the pending-image hooks behind Ctrl-V, Ctrl-S's selection copy, and the
//! session's confirm and hidden-secret reads — the editor on a TTY, one piped line otherwise —
//! and the masks a line typing a secret is echoed and remembered under.
const std = @import("std");
const logo = @import("../app/logo.zig");
const line_edit = @import("line_edit/line_edit.zig");
const clipboard = @import("../clipboard.zig");
const session_mod = @import("session.zig");
const handlers = @import("handlers.zig");
const appearance = @import("handlers/appearance.zig");
const attachments = @import("attachments.zig");
const remoteEvents = @import("remoteEvents.zig");
const screen = @import("screen.zig");
const skin = @import("../app/skin.zig");
const reveal = @import("render/logoFx/reveal.zig");
const terminal = @import("screen/terminal.zig");
const key = @import("llm/key.zig");
const turn = @import("handlers/pair/turn.zig");
const commands = @import("commands.zig");

const Session = session_mod.Session;

var anim_frames: u32 = 0;

// Idle hook: at the prompt, poll the live events feed (so a peer's name/colour change surfaces
// without a keystroke) and, in screen mode, re-measure the terminal; a SIGWINCH wakes it at once.
pub const IdleCtx = struct { session: *Session, io: std.Io, screen: ?*screen.Screen = null };
pub fn idleTick(raw: *anyopaque) bool {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    const resized_now = terminal.takeResize();
    if (c.screen) |s| if (skin.animating()) {
        // The prompt keeps its letters under the picture skins, so only a recoloured one redraws it.
        const moved = reveal.skinFrame(s, null, 0) and !skin.traitsOf(skin.get()).replaces_letters;
        anim_frames +%= 1;
        if (anim_frames % 6 != 0 and !resized_now) return moved; // the feed and the size keep their ~500ms pace
    };
    const resized = if (c.screen) |s| s.tick() else false;
    const evented = remoteEvents.pollEvents(c.session, c.io);
    const linked = remoteEvents.pollFileLink(c.session, c.io);
    return resized or evented or linked; // true → the line editor repaints the prompt
}

// Single-click on the pinned logo: advance the accent, mirroring the browser logo.
pub fn logoCycle(raw: *anyopaque) void {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    if (appearance.eggOff()) return;
    handlers.cycleTheme(c.session);
}

// Double-click on the pinned logo: set a random custom colour outside the preset list. The
// click time seeds the RNG so each double-click lands on a different hue.
pub fn logoCustom(raw: *anyopaque) void {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    if (appearance.eggOff()) return;
    const seed: u64 = @bitCast(std.Io.Clock.now(.awake, c.io).toMilliseconds());
    handlers.randomCustomTheme(c.session, seed);
}

// The line editor's pending-image hooks: Ctrl-V (or a ⌘V pasting an image file's path) holds a
// picture against the line as an `[Image #N …]` marker; abandoning the line drops what it stood for.
pub fn pendingPaste(raw: *anyopaque, before: []const u8, label: []u8, text: []u8) line_edit.PasteResult {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    return attachments.pasteAtPrompt(c.session, c.io, before, label, text);
}

pub fn pendingAddPath(raw: *anyopaque, text: []const u8, before: []const u8, label: []u8) ?usize {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    return attachments.capturePendingPath(c.session, c.io, text, before, label);
}

pub fn pendingKeep(raw: *anyopaque, kept: []const usize) void {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    c.session.keepPending(kept);
}

pub fn pendingCount(raw: *anyopaque) usize {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    return c.session.pending.items.len;
}

// Ctrl-S in full-screen mode: copy the current visual selection to the clipboard and note it.
pub fn copySelection(raw: *anyopaque, text: []const u8) void {
    const c: *IdleCtx = @ptrCast(@alignCast(raw));
    clipboard.writeText(c.session.gpa, c.io, text) catch {
        logo.err("could not copy the selection to the clipboard\n", .{});
        return;
    };
    logo.print("copied {d} chars to the clipboard\n", .{text.len});
}

/// The server calls' watch (see netWait.zig): a Ctrl-C ends the call; whatever else was typed
/// while it ran is kept for the prompt.
pub fn pollKeep(ctx: *anyopaque, timeout_ms: i32) bool {
    const ed: *line_edit.Editor = @ptrCast(@alignCast(ctx));
    return ed.pollKeep(timeout_ms);
}

pub fn pollCancel(ctx: *anyopaque, timeout_ms: i32) bool {
    const ed: *line_edit.Editor = @ptrCast(@alignCast(ctx));
    return ed.pollInterrupt(timeout_ms);
}

// The in-app confirm a deferred plan clearChat shows (llm-contract §10): the same TTY
// keypress prompt the /upload guard uses. `ctx` is the interactive loop's line editor.
pub fn editorConfirm(ctx: ?*anyopaque, question: []const u8) bool {
    const ed: *line_edit.Editor = @ptrCast(@alignCast(ctx.?));
    return ed.confirm(question);
}

pub fn editorSecret(ctx: ?*anyopaque, question: []const u8, out: []u8) ?usize {
    const ed: *line_edit.Editor = @ptrCast(@alignCast(ctx.?));
    return ed.readSecret(question, out);
}

/// Piped mode's clearChat confirm and `/llm key` read: ONE line from the SAME buffered stdin reader
/// the command loop uses, so a scripted "y" (or key) after its command is seen. EOF declines.
pub const PipedConfirm = struct {
    r: *std.Io.Reader,

    pub fn confirm(ctx: ?*anyopaque, question: []const u8) bool {
        const self: *PipedConfirm = @ptrCast(@alignCast(ctx.?));
        logo.print("{s} (y/N) ", .{question});
        const line = (self.r.takeDelimiter('\n') catch return false) orelse return false;
        const ans = std.mem.trim(u8, line, " \t\r");
        return std.ascii.eqlIgnoreCase(ans, "y") or std.ascii.eqlIgnoreCase(ans, "yes");
    }

    /// The key line is copied out and its bytes in the reader's buffer zeroed; nothing echoes it.
    pub fn secret(ctx: ?*anyopaque, question: []const u8, out: []u8) ?usize {
        const self: *PipedConfirm = @ptrCast(@alignCast(ctx.?));
        logo.print("{s}\n", .{question});
        const line = (self.r.takeDelimiter('\n') catch return null) orelse return null;
        defer std.crypto.secureZero(u8, line);
        const t = std.mem.trim(u8, line, " \t\r");
        if (t.len > out.len) return null;
        @memcpy(out[0..t.len], t);
        return t.len;
    }
};

pub const Mask = struct { echo: []const u8, history: []const u8 };

/// Where a `/connect` mask is written: its echo grows (each token becomes the mask), its history
/// only shrinks. An echo past the room is `/connect ••••••••`.
pub const MaskBuf = struct { echo: [line_edit.max_line * 2]u8 = undefined, history: [line_edit.max_line + 16]u8 = undefined };

/// A line typing a secret: a key after `/llm key`, a password after `/pair turn`'s username, or a
/// token after a `/connect` URL.
pub fn maskOf(line: []const u8, mb: *MaskBuf) ?Mask {
    if (key.typesKey(line)) return .{ .echo = key.masked_echo, .history = key.masked_history };
    if (turn.typesPassword(line)) return .{ .echo = turn.masked_echo, .history = turn.masked_history };
    return maskConnect(line, mb);
}

const MASK = "••••••••";

/// `/connect <url> <token>…` echoed with each typed token as the mask and remembered as its URLs
/// alone (a recalled connect takes the saved credential); split as `parseConnectArgs` splits it —
/// a comma separates too — so every word it takes as a token is masked. Null when none was typed.
fn maskConnect(line: []const u8, mb: *MaskBuf) ?Mask {
    const cmd = commands.parseCommand(line);
    if (commands.verbOf(cmd.word) != .connect) return null;
    var echo: std.Io.Writer = .fixed(&mb.echo);
    var hist: std.Io.Writer = .fixed(&mb.history);
    var typed_token = false;
    var after_url = false;
    var overflow = false; // the echo's room is spent
    var hist_full = false;
    echo.writeAll("/connect") catch unreachable;
    hist.writeAll("/connect") catch unreachable;
    var it = std.mem.tokenizeAny(u8, cmd.arg, " ,\t");
    while (it.next()) |word| {
        const is_token = after_url and !commands.looksLikeServerUrl(word);
        after_url = !is_token;
        typed_token = typed_token or is_token;
        if (!overflow) echo.print(" {s}", .{if (is_token) MASK else word}) catch {
            overflow = true;
        };
        if (!is_token) hist.print(" {s}", .{word}) catch {
            hist_full = true;
        };
    }
    if (!typed_token) return null;
    return .{ .echo = if (overflow) "/connect " ++ MASK else echo.buffered(), .history = if (hist_full) "/connect" else hist.buffered() };
}
