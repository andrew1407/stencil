//! A paired guest's message at the host's console (contracts/pair/pair-contract.md §6b, §6c): answered
//! in turn as this console's own, with the access its sender has by then and only `chat.guestOps`
//! over the shared picture; a plan beyond that changes nothing and says why.
//! Twin: `turnOf` in browser/js/llm/chat/pairChat.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const llm = @import("../../../llm.zig");
const logo = @import("../../../app/logo.zig");
const inert = @import("../../render/inert.zig");
const Session = @import("../../session.zig").Session;
const clearPromptLine = @import("../../remoteEvents/poll.zig").clearPromptLine;
const run = @import("../../llm/run.zig");
const flushSync = @import("../../remoteEvents/push.zig").flushSync;
const chat = @import("chat.zig");
const pictures = @import("pictures.zig");
const share = @import("share.zig");

const asks = "\"{s}\" asks: {s}{s}\n";
const waits = "  answering it now — what you type waits until the answer is in\n";

/// A refusal too long for its buffer still refuses: its length is what holds a turn's plan back.
pub const unchanged = "Nothing was changed.";

/// What a guest's turn says for a plan beyond `chat.guestOps`; the browser's words.
pub fn guestOpsNote(buf: []u8, name: []const u8) []const u8 {
    return std.fmt.bufPrint(buf, "{s}'s message can only edit the shared picture, so nothing was changed.", .{if (name.len == 0) "A guest" else name}) catch unchanged;
}

/// And with the editor on a picture the host does not share.
pub fn unsharedNote(buf: []u8, name: []const u8) []const u8 {
    return std.fmt.bufPrint(buf, "The editor shows a project that is not shared, so {s}'s message changed nothing.", .{if (name.len == 0) "the guest" else name}) catch unchanged;
}

/// Whether every action `plan` names is one of `chat.guestOps`; variants are files beside the host's
/// picture, never the shared picture, so a plan carrying any is beyond them.
pub fn mayRun(plan: *const llm.Plan) bool {
    for (plan.actions) |a| if (!guestOp(a)) return false;
    return plan.variants.len == 0;
}

fn guestOp(a: llm.Action) bool {
    for (pair.config.chat_guest_ops) |op| if (std.mem.eql(u8, op, @tagName(a))) return true;
    return false;
}

/// Whether the editor shows the project this host shares.
pub fn showsShared(session: *Session) bool {
    return session.hasImage() and share.onHost(session, session.pair.address());
}

/// Why a guest's turn may change nothing whatever its plan: it views, or the editor shows a
/// picture the host does not share; empty when it may.
fn standing(buf: []u8, access: pair.config.Access, shared: bool, name: []const u8) []const u8 {
    if (access == .view) return chat.viewerGuestNote(buf, name);
    return if (shared) "" else unsharedNote(buf, name);
}

/// As host, the guests' messages waiting, each answered as this console's own turn by its sender.
pub fn answer(session: *Session, io: std.Io, p: *pair.Pairing) bool {
    if (!session.pair.chat_share) return false;
    const s = &session.pair;
    var printed = false;
    for (0..(pair.config.Caps{}).maxChatPending) |_| {
        var post = p.takeChatPost(session.gpa) orelse break;
        defer post.deinit(session.gpa);
        defer p.chatPostDone();
        clearPromptLine(&printed);
        var nb: inert.Buf = undefined;
        const text = inert.copy(session.gpa, post.text);
        defer text.free(session.gpa);
        var cb: [32]u8 = undefined;
        logo.print(asks, .{ inert.name(&nb, post.name), text.text, pictures.countNote(&cb, post.images.len) });
        logo.print(waits, .{});
        s.turn_guest = true;
        s.turn_link = post.link;
        s.turn_pictures = post.images;
        s.turn_by_len = @min(post.name.len, s.turn_by_buf.len);
        @memcpy(s.turn_by_buf[0..s.turn_by_len], post.name[0..s.turn_by_len]);
        s.refuse_len = standing(&s.refuse_buf, post.access, showsShared(session), post.name).len;
        _ = run.promptTurn(session, io, post.text) catch {};
        chat.turnEnd(session);
        flushSync(session, false); // what it changed reaches the guests now, not at this console's next command
    }
    return printed;
}

/// Why a guest's turn ends unanswered (§6c): its sender left or was removed, the host stopped sharing,
/// or the pairing ended; null while it may go on, and for the host's own turn.
pub fn gone(session: *Session) ?[]const u8 {
    const s = &session.pair;
    if (!s.turn_guest) return null;
    const p = s.pairing orelse return "the pairing ended";
    if (p.status().state != .hosting) return "the pairing ended";
    if (!s.chat_share or !p.chatShared()) return "the chat is no longer shared";
    return if (p.chatSenderHere(s.turn_link)) null else "they left";
}

/// True, and said why, when the turn's sender went: nothing it was answered is applied or sent.
pub fn stopped(session: *Session) bool {
    const why = gone(session) orelse return false;
    var nb: inert.Buf = undefined;
    logo.note(not_answered, .{ inert.name(&nb, chat.guestName(session)), why });
    return true;
}

const not_answered = "\"{s}\"'s message was not answered — {s}\n";

/// What a guest's turn waits under: the console's own watch (Ctrl-C) and its sender going, which
/// stops the request in flight.
pub const Watch = struct {
    session: *Session,
    io: std.Io,
    inner: ?llm.Waiter,

    pub fn waiter(self: *Watch) llm.Waiter {
        const w = self.inner;
        return .{ .ctx = self, .poll = poll, .beat_ctx = if (w) |x| x.beat_ctx else null, .beat = if (w) |x| x.beat else null, .timeout_ms = llm.request_timeout_ms };
    }

    fn poll(ctx: *anyopaque, timeout_ms: i32) bool {
        const self: *Watch = @ptrCast(@alignCast(ctx));
        if (self.inner) |w| {
            if (w.poll(w.ctx, timeout_ms)) return true;
        } else self.io.sleep(.fromMilliseconds(timeout_ms), .awake) catch {};
        return gone(self.session) != null;
    }
};

test "every guest op is an op this console runs under that name" {
    inline for (pair.config.chat_guest_ops) |op| try std.testing.expect(@hasField(llm.Action, op));
}

test "a guest's notes name who asked" {
    var buf: [512]u8 = undefined;
    try std.testing.expectEqualStrings("Ann's message can only edit the shared picture, so nothing was changed.", guestOpsNote(&buf, "Ann"));
    try std.testing.expect(std.mem.startsWith(u8, guestOpsNote(&buf, ""), "A guest's message"));
    try std.testing.expect(std.mem.indexOf(u8, unsharedNote(&buf, ""), "so the guest's message changed nothing") != null);
    try std.testing.expect(std.mem.startsWith(u8, standing(&buf, .view, true, "Ann"), "Ann joined as a viewer"));
    try std.testing.expect(std.mem.startsWith(u8, standing(&buf, .edit, false, "Ann"), "The editor shows a project that is not shared"));
    try std.testing.expectEqualStrings("", standing(&buf, .edit, true, "Ann"));
    var tiny: [8]u8 = undefined;
    for ([_][]const u8{ guestOpsNote(&tiny, "Ann"), unsharedNote(&tiny, "Ann"), chat.viewerGuestNote(&tiny, "Ann"), chat.viewerOwnNote(&tiny, "Studio") }) |note|
        try std.testing.expect(note.len != 0);
    var session = Session{ .gpa = std.testing.allocator };
    defer session.deinit();
    try std.testing.expect(!showsShared(&session));
}
