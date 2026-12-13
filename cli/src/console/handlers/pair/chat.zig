//! The shared assistant chat in the console (contracts/pair/pair-contract.md §6c): `/pair chat on|off`
//! as host, each turn sent to the guests with its answer, a refused plan saying why (guestTurn.zig);
//! as guest the host's entries printed and its prompts sent to the host.
//! Twin: browser/js/llm/chat/pairChat.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const logo = @import("../../../app/logo.zig");
const inert = @import("../../render/inert.zig");
const Session = @import("../../session.zig").Session;
const clearPromptLine = @import("../../remoteEvents/poll.zig").clearPromptLine;
const llm = @import("../../../llm.zig");
const guestTurn = @import("guestTurn.zig");
const pictures = @import("pictures.zig");

// The words this file says; a host's and its guests' names and texts reach the terminal inert.
const said = struct {
    const usage = "usage: /pair chat [on|off] — share this console's assistant chat with its guests\n";
    const host_only = "only the host shares its chat — '/pair host' first\n";
    const state = "sharing the assistant chat: {s}\n";
    const on = "\"{s}\" shares its assistant chat — your prompts go to its assistant\n";
    const off = "\"{s}\" stopped sharing its chat — your prompts are your own again\n";
    const not_taken = "the host did not take the message ({s})\n";
    const ready = "\"{s}\"'s assistant: {s}\n";
    const locked = "\"{s}\" shares its assistant chat, so its assistant answers here — the settings are the host's until it stops\n";
    const no_answer = "The assistant did not answer this one.";
    const ask_dropped = "The assistant's question with choices was dropped: a guest's message raises no card on the host's console.";
};

/// What a viewer's assistant turn says instead of changing anything (§6b); the browser's words.
pub fn viewerOwnNote(buf: []u8, host: []const u8) []const u8 {
    return std.fmt.bufPrint(buf, "You joined {s} as a viewer, so nothing was changed — ask the host to make you an editor.", .{host}) catch guestTurn.unchanged;
}

pub fn viewerGuestNote(buf: []u8, name: []const u8) []const u8 {
    return std.fmt.bufPrint(buf, "{s} joined as a viewer, so nothing was changed — make them an editor with '/pair access' to let their requests edit.", .{if (name.len == 0) "This guest" else name}) catch guestTurn.unchanged;
}

pub fn doChat(session: *Session, arg: []const u8) void {
    const eq = std.ascii.eqlIgnoreCase;
    const want: ?bool = if (eq(arg, "on")) true else if (eq(arg, "off")) false else if (arg.len == 0) null else return logo.err(said.usage, .{});
    const p = session.pair.pairing orelse return logo.err(said.host_only, .{});
    if (p.status().state != .hosting) return logo.err(said.host_only, .{});
    if (want) |on| if (on != session.pair.chat_share) {
        session.pair.chat_share = on;
        share(session, p);
    };
    logo.print(said.state, .{if (session.pair.chat_share) "on" else "off"});
}

/// As host, every guest's transcript restarts from this console's conversation (or stops).
pub fn share(session: *Session, p: *pair.Pairing) void {
    const s = &session.pair;
    s.chat_pending = 0;
    if (!s.chat_share) return p.shareChat(false, &.{});
    var entries: std.ArrayList(pair.chat.Entry) = .empty;
    defer entries.deinit(session.gpa);
    for (session.chat_history.items) |t| {
        s.chat_seq += 1;
        const user = t.role == .user;
        const by = if (!user) "" else if (!t.peer) p.name() else if (t.by.len == 0) "Guest" else t.by;
        entries.append(session.gpa, .{ .id = s.chat_seq, .role = if (user) .user else .assistant, .text = t.text, .by = by }) catch break;
    }
    p.chatStatus(true); // before the transcript, which carries it: a console always has an assistant set up
    p.shareChat(true, entries.items);
}

fn sharing(session: *Session) ?*pair.Pairing {
    const p = session.pair.pairing orelse return null;
    return if (session.pair.chat_share and p.chatShared()) p else null;
}

/// A turn starts: true when it went to the host instead (a guest while the host's chat shows); as host
/// its message and a pending answer go out; a viewer's own turn may change nothing.
pub fn turnBegin(session: *Session, text: []const u8) bool {
    if (sentToHost(session, text)) return true;
    const s = &session.pair;
    if (!s.turn_guest) if (s.pairing) |p| {
        const st = p.status();
        if (st.state == .joined and st.access == .view) s.refuse_len = viewerOwnNote(&s.refuse_buf, st.peerName()).len;
    };
    const p = sharing(session) orelse return false;
    s.chat_seq += 1;
    const by = if (!s.turn_guest) p.name() else if (s.turn_by_len == 0) "Guest" else s.turn_by_buf[0..s.turn_by_len];
    var pb: pictures.Buf = undefined;
    p.chatEntry(.{ .id = s.chat_seq, .role = .user, .text = text, .by = by, .images = pictures.ofTurn(session, &pb) });
    s.chat_seq += 1;
    s.chat_pending = s.chat_seq;
    p.chatEntry(.{ .id = s.chat_pending, .role = .assistant, .text = "…", .pending = true });
    return false;
}

/// Why this turn's plan may change nothing; empty when it may.
pub fn refusal(session: *const Session) []const u8 {
    return session.pair.refuse_buf[0..session.pair.refuse_len];
}

/// Whether a paired guest sent this turn: its words are never the user's own (§6c).
pub fn byGuest(session: *const Session) bool {
    return session.pair.turn_guest;
}

/// The paired guest who sent this turn, "" for none or a nameless one.
pub fn guestName(session: *const Session) []const u8 {
    return if (session.pair.turn_guest) session.pair.turn_by_buf[0..session.pair.turn_by_len] else "";
}

/// This turn's text as the §10 echo guards may read it: none of a guest's, nor an `ask` card's labels (the model's).
pub fn ownWords(session: *const Session, text: []const u8) []const u8 {
    return if (session.pair.turn_guest or session.turn_from_card) "" else text;
}

/// The answer settles the pending entry, with its notes; true when `plan` would change something and
/// may not run — a viewer's (§6b), or a guest's naming an op outside `chat.guestOps` (§6c) — said why.
pub fn turnReply(session: *Session, plan: *const llm.Plan) bool {
    const s = &session.pair;
    const edits = plan.actions.len + plan.variants.len != 0;
    if (edits and s.turn_guest and s.refuse_len == 0 and !guestTurn.mayRun(plan))
        s.refuse_len = guestTurn.guestOpsNote(&s.refuse_buf, s.turn_by_buf[0..s.turn_by_len]).len;
    const refused = edits and refusal(session).len != 0;
    if (refused) logo.note("{s}\n", .{refusal(session)});
    if (refused) replayedNotDone(session);
    const dropped = s.turn_guest and plan.ask != null;
    if (dropped) logo.note("{s}\n", .{said.ask_dropped});
    settle(session, plan.reply, plan.warnings, refused, dropped);
    return refused;
}

// The model is replayed a refused turn with the fact first, or it trusts its own words and builds on edits never made.
fn replayedNotDone(session: *Session) void {
    if (!session.chat_on or session.chat_history.items.len == 0) return;
    const last = &session.chat_history.items[session.chat_history.items.len - 1];
    const text = std.fmt.allocPrint(session.gpa, "[Not applied: {s}] My reply, none of it done: {s}", .{ refusal(session), last.text }) catch return;
    session.gpa.free(last.text);
    last.text = text;
}

fn settle(session: *Session, reply: []const u8, notes: []const []const u8, refused: bool, dropped: bool) void {
    const s = &session.pair;
    if (s.chat_pending == 0) return;
    const p = sharing(session) orelse return;
    var out: std.Io.Writer.Allocating = .init(session.gpa);
    defer out.deinit();
    out.writer.writeAll(reply) catch return;
    for (notes) |n| out.writer.print("\n{s}", .{n}) catch return;
    if (refused) out.writer.print("\n{s}", .{refusal(session)}) catch return;
    if (dropped) out.writer.print("\n{s}", .{said.ask_dropped}) catch return;
    p.chatEntry(.{ .id = s.chat_pending, .role = .assistant, .text = out.written() });
    s.chat_answered = s.chat_pending;
    s.chat_pending = 0;
}

/// The turn is over: an answer that never came says so, and the sender and refusal go.
pub fn turnEnd(session: *Session) void {
    const s = &session.pair;
    if (s.chat_pending != 0) if (sharing(session)) |p| p.chatEntry(.{ .id = s.chat_pending, .role = .assistant, .text = said.no_answer });
    pictures.turnEnd(session, sharing(session));
    s.chat_pending = 0;
    s.turn_guest = false;
    s.turn_by_len = 0;
    s.refuse_len = 0;
}

/// As guest, what the host's chat sent since: on or off, and each settled entry, printed in order.
pub fn showHost(session: *Session) bool {
    var printed = false;
    for (0..256) |_| {
        var e = pair.exchange.takeChat(session.gpa, session.pair.address()) orelse break;
        defer e.deinit(session.gpa);
        if (e.ready) |r| if (session.pair.chat_shown and session.pair.chat_ready != r) {
            session.pair.chat_ready = r;
            clearPromptLine(&printed);
            var hb: inert.Buf = undefined;
            logo.print(said.ready, .{ inert.name(&hb, session.pair.hostName()), readyWord(r) });
        };
        if (e.ready != null or (e.on == null and (e.pending or !session.pair.chat_shown))) continue;
        clearPromptLine(&printed);
        var nb: inert.Buf = undefined;
        if (e.on) |on| {
            session.pair.chat_shown = on;
            session.pair.chat_ready = null;
            const host = inert.name(&nb, session.pair.hostName());
            if (on) logo.print(said.on, .{host}) else logo.print(said.off, .{host});
            continue;
        }
        const text = inert.copy(session.gpa, e.text);
        defer text.free(session.gpa);
        logo.print("  {s}: {s}\n", .{ if (e.role == .user) inert.name(&nb, e.by) else "assistant", text.text });
        if (!pictures.show(session, &e)) break;
    }
    return printed;
}

fn readyWord(ready: ?bool) []const u8 {
    const r = ready orelse return "waiting for the host to say";
    return if (r) "connected" else "not connected";
}

/// As guest while the host's chat shows, `/llm` names the host's assistant and changes nothing (§6c): true when it did.
pub fn llmLocked(session: *Session, arg: []const u8) bool {
    if (!session.pair.chat_shown) return false;
    var nb: inert.Buf = undefined;
    const host = inert.name(&nb, session.pair.hostName());
    const shown = std.mem.trim(u8, arg, " \t");
    if (shown.len == 0 or std.ascii.eqlIgnoreCase(shown, "show")) logo.print(said.ready, .{ host, readyWord(session.pair.chat_ready) }) else logo.err(said.locked, .{host});
    return true;
}

/// As guest while the host's chat shows, `text` goes to the host instead of this console's assistant.
pub fn sentToHost(session: *Session, text: []const u8) bool {
    if (!session.pair.chat_shown) return false;
    const c = session.findServer(session.pair.address()) orelse {
        logo.err(said.not_taken, .{"not connected"});
        return true;
    };
    const body = pictures.postBody(session, text) orelse return true;
    defer session.gpa.free(body);
    const res = c.request(.POST, "/pair/chat", body, "application/json") catch |e| {
        logo.err(said.not_taken, .{@errorName(e)});
        return true;
    };
    session.gpa.free(res);
    session.consumeAttachments(); // taken with these words, as a turn of its own spends them
    return true;
}

test "a viewer's notes name who views" {
    var buf: [512]u8 = undefined;
    try std.testing.expect(std.mem.startsWith(u8, viewerGuestNote(&buf, ""), "This guest joined as a viewer"));
    try std.testing.expect(std.mem.indexOf(u8, viewerOwnNote(&buf, "Studio"), "joined Studio as a viewer") != null);
}
