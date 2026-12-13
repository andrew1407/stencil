//! The session's chat transcript (contract §12) and the pending `ask` card (§11) — the
//! conversation state a `/prompt` turn appends to and a fetched project restores.
const Session = @import("../session.zig").Session;
const llm = @import("../../llm.zig");

/// Drop every saved conversation turn (the `/chat clear` local half; §12).
pub fn clearChat(self: *Session) void {
    for (self.chat_history.items) |t| freeTurn(self, t);
    self.chat_history.clearRetainingCapacity();
}

/// Whether the conversation rides the project (§12 `/chat on`): never while this console shares it
/// with paired guests (pair-contract §6c), which stores the shared chat nowhere.
pub fn chatStored(self: *const Session) bool {
    return self.chat_on and !self.pair.chat_share;
}

/// Append one conversation turn (owned copy of `text`), trimming the history to the
/// most recent 32 turns (the §7/§12 bound) — the same pattern ask_options uses.
pub fn appendChatTurn(self: *Session, role: llm.ChatRole, text: []const u8) !void {
    return append(self, .{ .role = role, .text = text });
}

/// The user's turn; one answering an `ask` card by number is the picked options' labels, marked so.
pub fn appendOwnTurn(self: *Session, text: []const u8) !void {
    return append(self, .{ .role = .user, .text = text, .card = self.turn_from_card });
}

/// A paired guest's message (pair-contract §6c): replayed as a user turn, never the user's own words.
pub fn appendGuestTurn(self: *Session, text: []const u8, by: []const u8) !void {
    return append(self, .{ .role = .user, .text = text, .peer = true, .by = by });
}

fn freeTurn(self: *Session, t: llm.Turn) void {
    self.gpa.free(t.text);
    self.gpa.free(t.by);
}

fn append(self: *Session, turn: llm.Turn) !void {
    var kept = turn;
    kept.text = try self.gpa.dupe(u8, turn.text);
    errdefer self.gpa.free(kept.text);
    kept.by = try self.gpa.dupe(u8, turn.by);
    errdefer self.gpa.free(kept.by);
    try self.chat_history.append(self.gpa, kept);
    while (self.chat_history.items.len > llm.max_chat_messages) freeTurn(self, self.chat_history.orderedRemove(0));
}

/// Replace the whole history with `turns` (a §12 restore), taking ownership of the
/// slice and its texts (as returned by llm.parseChatDoc).
pub fn adoptChatTurns(self: *Session, turns: []llm.Turn) void {
    self.clearChat();
    defer self.gpa.free(turns);
    self.chat_history.ensureTotalCapacity(self.gpa, turns.len) catch {
        for (turns) |t| self.gpa.free(t.text);
        return;
    };
    for (turns) |t| {
        var kept = t;
        kept.restored = true; // a saved document's words are not this session's user's (§10 echo guard)
        self.chat_history.appendAssumeCapacity(kept);
    }
}

/// Drop the pending `ask` card's options (contract §11) — called when a new card
/// replaces it, when one is answered, and at teardown.
pub fn clearAsk(self: *Session) void {
    for (self.ask_options) |o| self.gpa.free(o);
    if (self.ask_options.len != 0) self.gpa.free(self.ask_options);
    self.ask_options = &.{};
    self.ask_multi = false;
}
