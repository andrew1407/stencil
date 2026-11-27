//! `/prompt` — one assistant turn end to end: assemble the request (§4), wait on the
//! transport with the spinner, then hand the reply to plan.zig. The turn owns its upload
//! set and its deferred §10 chat clear.
const std = @import("std");
const inert = @import("../render/inert.zig");
const logo = @import("../../app/logo.zig");
const llm = @import("../../llm.zig");
const Session = @import("../session.zig").Session;
const handlers = @import("../handlers.zig");
const spinner = @import("../render/spinner.zig");
const config = @import("config.zig");
const attach = @import("attach.zig");
const plan = @import("plan.zig");
const key = @import("key.zig");
const pairChat = @import("../handlers/pair/chat.zig");
const guestTurn = @import("../handlers/pair/guestTurn.zig");
const pictures_only = @import("../handlers/pair/pictures.zig").pictures_only;
const resolveServerAuth = config.resolveServerAuth;
const consoleContext = config.consoleContext;
const promptImageB64 = attach.promptImageB64;
const uploadsB64 = attach.uploadsB64;
const edgeMapB64 = attach.edgeMapB64;
const runPlanOutcome = plan.runPlanOutcome;

pub fn doPrompt(session: *Session, io: std.Io, arg: []const u8) !void {
    _ = try promptTurn(session, io, arg);
}

/// One `/prompt` turn; true when the model answered and its plan ran (the one-shot's exit status).
pub fn promptTurn(session: *Session, io: std.Io, arg: []const u8) !bool {
    const typed = std.mem.trim(u8, arg, " \t");
    if (typed.len == 0 and session.pair.turn_pictures.len == 0) {
        logo.err("prompt needs text — e.g. '/prompt rotate this left and make it b&w'\n", .{});
        return false;
    }
    if (pairChat.turnBegin(session, typed)) return true;
    const gpa = session.gpa;
    // The turn owns this upload set; a guest's (§6c) leaves it staged for the host's own next message.
    const guest = pairChat.byGuest(session);
    defer if (!guest) session.consumeAttachments();
    defer finishChatClear(session); // §10: at the END of the turn, after any continuation round
    defer pairChat.turnEnd(session); // §6c: an answer that never came settles too
    // Contract §11.4: "2" or "1,3" answers the last ask card by number, expanded to the option LABELS
    // every other surface sends. Anything else is an ordinary prompt and simply drops the card.
    var answer_buf: ?[]u8 = null;
    defer if (answer_buf) |b| gpa.free(b);
    const text = blk: {
        if (session.ask_options.len == 0 or guest) break :blk if (typed.len == 0) pictures_only else typed; // the host's card is the host's to answer
        const resolved = try llm.resolveAskAnswer(gpa, session.ask_options, session.ask_multi, typed);
        session.clearAsk();
        if (resolved) |r| {
            answer_buf = r;
            var b: inert.Buf = undefined;
            logo.print("→ {s}\n", .{inert.name(&b, r)});
            break :blk r;
        }
        break :blk typed;
    };
    const cfg = try session.llmConfig(io);
    key.dropExpired(session, io, cfg); // §5: an expired key never rides a request

    // stencil-server: resolve the endpoint + bearer, preferring a live /connect token.
    const auth: ?config.ServerAuth = if (cfg.provider == .stencil_server)
        (try resolveServerAuth(session, cfg)) orelse return false // message printed
    else
        null;
    defer if (auth) |x| x.deinit(gpa);
    const server_url: []const u8 = if (auth) |x| x.url else "";
    const server_token: []const u8 = if (auth) |x| x.token else "";

    // §7 auto-continuation: a plan that LOADED a picture but drew no layout could not have traced it
    // (the attachment rode along before it existed) — re-send the turn ONCE with the new image in hand.
    var turn_text: []const u8 = text;
    // The continuation round RESTATES the request: with /chat off there is no history at
    // all, so a bare "continue" note would leave the model with no idea what was asked.
    var cont_text: ?[]u8 = null;
    defer if (cont_text) |c| gpa.free(c);
    // The console-context suffix (the §4 dynamic suffix): connections (URLs only — never
    // tokens), the active project, and each server's project names (best-effort fetch).
    var ctx_arena = std.heap.ArenaAllocator.init(gpa);
    defer ctx_arena.deinit();
    const ctx_made = if (guest) config.guestContext(session, ctx_arena.allocator()) else consoleContext(session, ctx_arena.allocator(), true);
    const console_ctx: []const u8 = ctx_made catch "";
    var round: usize = 0;
    while (round < 2) : (round += 1) {
        if (guest and guestTurn.stopped(session)) return false; // §6c: nothing more is asked for a sender gone
        // Attach the working image for vision (all three providers take images per the
        // contract); over the cap it is skipped with a note, never downscaled.
        // §6c: a guest's turn sees no picture of the host's but the shared project open in the editor.
        const b64: ?[]const u8 = if (session.hasImage() and (!guest or guestTurn.showsShared(session))) try promptImageB64(session) else null;
        // §7 edge map: the working snapshot through the core contour filter rides as a SECOND image,
        // current turn only. Dropped with the snapshot, or alone when only it is over the cap.
        var edge_b64: ?[]u8 = null;
        defer if (edge_b64) |e| gpa.free(e);
        if (b64 != null) edge_b64 = try edgeMapB64(session, llm.max_image_bytes);

        var imgs: std.ArrayList([]const u8) = .empty;
        defer imgs.deinit(gpa);
        if (b64) |w| try imgs.append(gpa, w);
        if (edge_b64) |e| try imgs.append(gpa, e);
        var att_b64: std.ArrayList([]u8) = .empty;
        defer {
            for (att_b64.items) |x| gpa.free(x);
            att_b64.deinit(gpa);
        }
        try uploadsB64(session, &att_b64); // a guest's turn sends its own pictures, never the host's uploads
        for (att_b64.items) |e| try imgs.append(gpa, e);
        // The suffix: console context always, plus the §7 edge-map sentence when it rides.
        const suffix: []u8 = if (edge_b64 != null and console_ctx.len != 0)
            try std.mem.join(gpa, "\n\n", &.{ console_ctx, llm.edge_map_suffix })
        else if (edge_b64 != null)
            try gpa.dupe(u8, llm.edge_map_suffix)
        else
            try gpa.dupe(u8, console_ctx);
        defer gpa.free(suffix);

        // What is happening in the user's terms, not the wire's: the assistant is thinking, roughly how
        // long that takes, and that Ctrl-C ends it. The line goes when the reply or the error lands.
        var spin = spinner.Spinner{};
        spin.start(if (session.cancel_poll != null)
            "thinking… this can take a minute (Ctrl-C to cancel)"
        else
            "thinking… this can take a minute");
        defer spin.stop(); // every exit: the pre-print hook must not outlive this frame

        // With /chat on the saved conversation is replayed (text-only, §7/§12) before the current turn;
        // off, the request is byte-for-byte the plain single-turn one. The system prompt is §4 + settings.
        const history: []const llm.Turn = if (session.chat_on) session.chat_history.items else &.{};
        var req = try llm.buildRequestWithSystem(gpa, cfg, llm.consoleSystemPrompt(), turn_text, imgs.items, server_url, server_token, history, suffix);
        defer req.deinit(gpa);
        var watch = guestTurn.Watch{ .session = session, .io = io, .inner = promptWaiter(session, &spin) };
        const posted = llm.postJson(gpa, io, &req, if (guest) watch.waiter() else watch.inner);
        spin.stop();
        const body = posted catch |e| {
            // §5: a missing anthropic key fails the turn, and the person is asked for it.
            if (e == error.LlmDisabled and cfg.provider == .anthropic and req.api_key == null) try key.askAgain(session, io, cfg);
            if (guest) _ = guestTurn.stopped(session);
            return false; // message printed
        };
        defer gpa.free(body);
        if (guest and guestTurn.stopped(session)) return false;

        const extracted = try llm.extractReply(gpa, cfg.provider, body);
        defer extracted.deinit(gpa);
        switch (extracted) {
            // stencil-server stopReason contract: truncated/refused replies are chat errors,
            // NEVER parsed as plans.
            .truncated => logo.err("the LLM response was truncated (stopReason \"max_tokens\") and was not parsed as a plan\n", .{}),
            .refusal => |t| if (t.len != 0) {
                var b: inert.Buf = undefined;
                logo.err("the LLM refused to answer: {s}\n", .{inert.name(&b, t)});
            } else {
                logo.err("the LLM refused to answer (stopReason \"refusal\")\n", .{});
            },
            .bad_reply => |d| {
                var b: inert.Buf = undefined;
                logo.err("unexpected LLM response: {s}\n", .{inert.name(&b, d)});
            },
            .text => |raw| {
                const outcome = try runPlanOutcome(session, io, raw, turn_text);
                if (outcome != .again or round != 0) return outcome != .failed;
                // The note is llm.continuation_note so the §12.1 gate that refuses it in the
                // persisted document and this writer can never drift apart.
                cont_text = gpa.print("{s}\n\n" ++ llm.continuation_note, .{text}) catch return true;
                turn_text = cont_text.?;
                continue;
            },
        }
        return false; // every non-text outcome above is terminal
    }
    return true;
}

/// The §10 clearChat deferral, run once the WHOLE turn (continuation included) settled: confirm,
/// then take the /chat clear path. Declining is a "clear canceled" note, never a failed plan.
pub fn finishChatClear(session: *Session) void {
    if (!session.pending_chat_clear) return;
    session.pending_chat_clear = false;
    const ask = session.confirm_fn orelse {
        logo.print("clear canceled\n", .{});
        return;
    };
    if (!ask(session.confirm_ctx, "Clear this conversation's chat history?")) {
        logo.print("clear canceled\n", .{});
        return;
    }
    handlers.doChat(session, "clear");
}

fn promptWaiter(session: *Session, spin: *spinner.Spinner) ?llm.Waiter {
    const poll = session.cancel_poll orelse return null;
    const ctx = session.cancel_ctx orelse return null;
    return .{ .ctx = ctx, .poll = poll, .beat_ctx = spin, .beat = spinBeat, .timeout_ms = llm.request_timeout_ms };
}

fn spinBeat(ctx: *anyopaque, now_ms: i64) void {
    const spin: *spinner.Spinner = @ptrCast(@alignCast(ctx));
    spin.beat(now_ms);
}
