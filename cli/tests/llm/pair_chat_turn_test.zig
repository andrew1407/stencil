//! The console's shared-chat turn (contracts/pair/pair-contract.md §6b, §6c): a viewer's request is
//! answered but its plan changes nothing and says why; a hosted turn sends its message by sender and
//! settles its pending answer, and an answer that never came settles too. A guest's turn is in
//! pair_guest_turn_test.zig.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const plan = @import("../../src/console/llm/plan.zig");
const pairChat = @import("../../src/console/handlers/pair/chat.zig");
const testing = std.testing;

test "pair chat: a viewer's plan is answered, changes nothing and says why" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const raw = "{\"reply\":\"Inverted.\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"}]}";
    session.pair.refuse_len = pairChat.viewerGuestNote(&session.pair.refuse_buf, "Bob").len;
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, threaded.io(), raw, "invert it"));
    try testing.expectEqual(@as(u8, 0), session.current().pixels[0]);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "Inverted.") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "Bob joined as a viewer, so nothing was changed") != null);
    try testing.expectEqual(@as(usize, 0), session.chat_history.items.len); // /chat off keeps no history
    session.chat_on = true;
    _ = try plan.runPlanOutcome(&session, threaded.io(), raw, "invert it");
    try testing.expectEqualStrings("[Not applied: Bob joined as a viewer, so nothing was changed — make them an editor with '/pair access' to let their requests edit.] My reply, none of it done: Inverted.", session.chat_history.items[1].text);
    try testing.expectEqual(@as(u8, 0), session.current().pixels[0]);
    session.chat_on = false;
    session.pair.refuse_len = 0;
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, threaded.io(), raw, "invert it"));
    try testing.expectEqual(@as(u8, 255), session.current().pixels[0]);
}

fn entries(p: *pair.Pairing, out: *std.ArrayList(u8)) !void {
    p.lock();
    defer p.unlock();
    for (p.host.?.chat.entries.items) |k| try out.print(testing.allocator, "{s}\n", .{k.json});
}

test "pair chat: a hosted turn sends its sender's message and settles its answer" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const p = try pair.Pairing.create(a, threaded.io(), "Studio", .{});
    session.pair.pairing = p;
    try p.startHosting();
    session.pair.chat_share = true;
    pairChat.share(&session, p);

    @memcpy(session.pair.turn_by_buf[0..3], "Ann");
    session.pair.turn_by_len = 3;
    session.pair.turn_guest = true;
    try testing.expect(!pairChat.turnBegin(&session, "hello"));
    _ = try plan.runPlanOutcome(&session, threaded.io(), "{\"reply\":\"Hi Ann.\",\"actions\":[]}", "hello");
    pairChat.turnEnd(&session);
    try testing.expect(!pairChat.turnBegin(&session, "and you?"));
    pairChat.turnEnd(&session);

    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(a);
    try entries(p, &out);
    try testing.expectEqualStrings(
        \\{"type":"chatEntry","id":1,"role":"user","text":"hello","by":"Ann","pending":false}
        \\{"type":"chatEntry","id":2,"role":"assistant","text":"Hi Ann.","by":"","pending":false}
        \\{"type":"chatEntry","id":3,"role":"user","text":"and you?","by":"Studio","pending":false}
        \\{"type":"chatEntry","id":4,"role":"assistant","text":"The assistant did not answer this one.","by":"","pending":false}
        \\
    , out.items);
}

test "pair chat: while a host's chat stands in, /llm names its assistant and changes nothing" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const config = @import("../../src/console/llm/config.zig");
    session.pair.setHost("Studio");
    session.pair.chat_shown = true;
    session.pair.chat_ready = true;
    try config.doLlm(&session, threaded.io(), "");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"Studio\"'s assistant: connected") != null);
    try config.doLlm(&session, threaded.io(), "model mine");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"Studio\" shares its assistant chat") != null);
    try testing.expect(session.llm_cfg == null); // nothing of its own was even read
    session.pair.chat_shown = false;
    try config.doLlm(&session, threaded.io(), "model mine");
    try testing.expectEqualStrings("mine", session.llm_cfg.?.model);
}

test "pair chat: only a host shares, with on or off; /llm show names the host's assistant while locked" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    pairChat.doChat(&session, "on");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "only the host shares its chat") != null);
    try testing.expect(!session.pair.chat_share);
    pairChat.doChat(&session, "sometimes");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "usage: /pair chat [on|off]") != null);
    const config = @import("../../src/console/llm/config.zig");
    session.pair.chat_shown = true;
    session.pair.chat_ready = null;
    try config.doLlm(&session, threaded.io(), "show");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"the host\"'s assistant: waiting for the host to say") != null);
    try config.doLlm(&session, threaded.io(), "key forget");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"the host\" shares its assistant chat") != null);
}
