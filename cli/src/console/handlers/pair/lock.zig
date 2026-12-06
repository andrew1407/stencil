//! A viewer guest on its host's project changes nothing there (contracts/pair/pair-contract.md §6b):
//! the one predicate every way in asks — a command, a pasted picture, the linked file, a sync push —
//! and the one reason each gives. Browser twin: browser/js/core/app/viewerLock.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const logo = @import("../../../app/logo.zig");
const commands = @import("../../commands.zig");
const Session = @import("../../session.zig").Session;
const chat = @import("chat.zig");

/// The pairing as it stands while this console is a `view` guest whose editor holds one of its
/// host's projects — picture open or dropped, the link is the host's; null while it may edit.
fn viewing(session: *const Session) ?pair.Status {
    const p = session.pair.pairing orelse return null;
    const url = session.remote_url orelse return null;
    if (session.remote_id == null or !pair.isPairAddress(url)) return null;
    const st = p.status();
    if (st.state != .joined or st.access != .view or !std.mem.eql(u8, url, st.address())) return null;
    return st;
}

pub fn locked(session: *const Session) bool {
    return viewing(session) != null;
}

/// True when refused, the reason said.
pub fn refuses(session: *const Session) bool {
    const st = viewing(session) orelse return false;
    var buf: [512]u8 = undefined;
    logo.note("{s}\n", .{chat.viewerOwnNote(&buf, st.peerName())});
    return true;
}

/// Whether `verb` changes the shown picture, its layout or its project's record. A bare line (no
/// `arg`) of some only lists or shows usage; a bare `/save` is the push to the host.
fn edits(verb: commands.Verb, arg: []const u8) bool {
    const bare = arg.len == 0;
    return switch (verb) {
        .upload, .source_upload, .blank, .paste, .unpaste, .undo, .redo, .reset, .project_description => true,
        .exec, .script, .script_run, .formula, .format, .fit, .rename, .project_color, .blank_color, .expire => !bare,
        .desktopsync => !bare and !std.ascii.eqlIgnoreCase(arg, "off"),
        .save => bare,
        .picture => std.ascii.startsWithIgnoreCase(std.mem.trimStart(u8, arg, " \t"), "open"),
        // By name on any connected server, not the shown project: the host's own 403 answers these.
        .keywords, .keywords_search, .keywords_add, .keywords_del => false,
        .browser, .desktop, .pair, .delete, .layout, .drop, .clear, .copy, .images, .theme, .mouse, .reveal_speed, .status, .help, .quit => false,
        .connect, .disconnect, .reconnect, .connections, .projects, .fetch, .sync, .prompt, .llm, .chat => false,
    };
}

/// True when `cmd` would edit and the lock refused it, the reason said.
pub fn refusesCommand(session: *const Session, cmd: commands.Command) bool {
    const would = if (commands.verbOf(cmd.word)) |verb|
        edits(verb, cmd.arg)
    else if (commands.actionOf(cmd.word, cmd.arg)) |action|
        action.arg.len != 0 or action.kind == .flip
    else
        false;
    return would and refuses(session);
}

test "the lock reads a bare listing as no edit, and a session that pairs with no one as unlocked" {
    try std.testing.expect(edits(.undo, "") and edits(.script, "@line (0, 0) (1, 1)") and edits(.save, ""));
    try std.testing.expect(!edits(.formula, "") and !edits(.save, "out.png") and !edits(.fetch, "p1") and !edits(.desktopsync, "off"));
    var session = Session{ .gpa = std.testing.allocator };
    defer session.deinit();
    try std.testing.expect(!locked(&session));
    try std.testing.expect(!refusesCommand(&session, commands.parseCommand("/rotate 1")));
}
