//! A paired guest's turn at the host's console (contracts/pair/pair-contract.md §6c): its plan runs only
//! `chat.guestOps` — one naming any other op, or carrying variants, is refused whole and says why — its
//! words are never the user's own for the §10 echo guards, and the host's card and uploads stay the host's.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const plan = @import("../../src/console/llm/plan.zig");
const run = @import("../../src/console/llm/run.zig");
const testing = std.testing;

const url = "https://abcd1234.pair.invalid/cat.png";

test "pair chat: a guest's plan runs chat.guestOps, and one naming any other op changes nothing" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    @memcpy(session.pair.turn_by_buf[0..3], "Ann");
    session.pair.turn_by_len = 3;
    session.pair.turn_guest = true;

    const mixed = "{\"reply\":\"Done.\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"},{\"op\":\"clear\"}]}";
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, io, mixed, "invert and clear"));
    try testing.expect(session.hasImage());
    try testing.expectEqual(@as(u8, 0), session.current().pixels[0]);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "Ann's message can only edit the shared picture, so nothing was changed.") != null);

    const variant = "{\"reply\":\"Two.\",\"actions\":[],\"variants\":[{\"label\":\"a\",\"actions\":[{\"op\":\"blank\",\"color\":\"#ffffff\"}]}]}";
    session.pair.refuse_len = 0;
    cap.buf.clearRetainingCapacity();
    _ = try plan.runPlanOutcome(&session, io, variant, "a blank one");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "can only edit the shared picture") != null);

    session.pair.refuse_len = 0;
    const allowed = "{\"reply\":\"Inverted.\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"}]}";
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, io, allowed, "invert it"));
    try testing.expectEqual(@as(u8, 255), session.current().pixels[0]);
}

test "pair chat: a guest's words never let a plan open a URL, on its turn or the host's next" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    session.chat_on = true;
    session.pair.turn_guest = true;
    _ = try plan.runPlanOutcome(&session, io, "{\"reply\":\"Noted.\",\"actions\":[]}", "remember " ++ url);
    try testing.expectEqual(@as(usize, 2), session.chat_history.items.len);
    try testing.expect(session.chat_history.items[0].peer and !session.chat_history.items[1].peer);

    session.pair.turn_guest = false;
    const open = "{\"reply\":\"Opening.\",\"actions\":[{\"op\":\"openUrl\",\"url\":\"" ++ url ++ "\"}]}";
    try testing.expectEqual(plan.Outcome.failed, try plan.runPlanOutcome(&session, io, open, "open the one from before"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "openUrl blocked") != null);
}

test "pair chat: a guest's plan carrying variants writes no file beside the host's picture" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    session.pair.turn_guest = true;
    const raw = "{\"reply\":\"Two.\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"}],\"variants\":[{\"label\":\"guest-variant\",\"actions\":[{\"op\":\"filter\",\"mode\":\"invert\"}]}]}";
    try testing.expectEqual(plan.Outcome.done, try plan.runPlanOutcome(&session, threaded.io(), raw, "two ways"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "A guest's message can only edit the shared picture") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "variant-guest-variant") == null);
    try testing.expectEqual(@as(u8, 0), session.current().pixels[0]);
}

fn hostCard(session: anytype) !void {
    const a = session.gpa;
    const opts = try a.alloc([]u8, 2);
    opts[0] = try a.dupe(u8, "red");
    opts[1] = try a.dupe(u8, "blue");
    session.ask_options = opts;
}

test "pair chat: a guest's turn neither raises an ask card nor answers the host's" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    session.pair.turn_guest = true;
    const asking = "{\"reply\":\"Which one?\",\"actions\":[],\"ask\":{\"question\":\"Which?\",\"options\":[{\"label\":\"one\"},{\"label\":\"two\"}]}}";
    _ = try plan.runPlanOutcome(&session, threaded.io(), asking, "pick for me");
    try testing.expectEqual(@as(usize, 0), session.ask_options.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "a guest's message raises no card") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "answer with /p") == null);

    try hostCard(&session);
    session.llm_env = .{ .provider = "anthropic" }; // no key: the turn stops before anything is sent
    _ = try run.promptTurn(&session, threaded.io(), "1");
    try testing.expectEqual(@as(usize, 2), session.ask_options.len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "→ red") == null);
}

test "pair chat: a guest's turn leaves the host's staged uploads unsent and staged" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try fixture.attachedSession(a);
    defer session.deinit();
    try session.addAttachment("broken.png", try a.dupe(u8, "not a picture"), .png, false);
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    session.llm_env = .{ .provider = "anthropic" }; // no key: the turn stops before anything is sent
    session.pair.turn_guest = true;
    _ = try run.promptTurn(&session, threaded.io(), "what is in my upload?");
    try testing.expectEqual(@as(usize, 3), session.liveAttachments().len);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "could not be attached") == null); // never encoded for the request

    session.pair.turn_guest = false;
    _ = try run.promptTurn(&session, threaded.io(), "what is in my upload?");
    try testing.expect(std.mem.indexOf(u8, cap.text(), "'broken.png' could not be attached") != null);
    try testing.expectEqual(@as(usize, 0), session.liveAttachments().len);
}
