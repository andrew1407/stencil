//! A guest's turn at the host's console ends unanswered once its sender leaves or is removed, the host
//! stops sharing or the pairing ends (contracts/pair/pair-contract.md §6c): nothing is asked of the
//! assistant for a sender already gone, its watch gives up on the request in flight, and no plan runs;
//! and the turn carries no picture of the host's but the shared one.
const std = @import("std");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const run = @import("../../src/console/llm/run.zig");
const pairChat = @import("../../src/console/handlers/pair/chat.zig");
const guestTurn = @import("../../src/console/handlers/pair/guestTurn.zig");
const rigMod = @import("../pair/rig.zig");
const Mock = @import("messages_mock.zig").Mock;
const testing = std.testing;

const plan_reply = "{\"model\":\"claude-opus-5\",\"stop_reason\":\"end_turn\",\"content\":[" ++
    "{\"type\":\"text\",\"text\":\"{\\\"version\\\":1,\\\"reply\\\":\\\"inverted\\\",\\\"actions\\\":[{\\\"op\\\":\\\"filter\\\",\\\"mode\\\":\\\"invert\\\"}]}\"}]}";

fn asGuest(session: anytype, link: u32) void {
    session.pair.turn_guest = true;
    session.pair.turn_link = link;
    @memcpy(session.pair.turn_by_buf[0..3], "Ann");
    session.pair.turn_by_len = 3;
}

test "pair chat: a guest's turn whose sender has gone asks the assistant nothing and changes nothing" {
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
    const mock = try Mock.start("200 OK", plan_reply);
    defer mock.deinit();
    const base = try mock.base(a);
    defer a.free(base);
    session.llm_env = .{ .provider = "anthropic", .base_url = base, .api_key = "sk-ant-test-abort-0123456789" };

    asGuest(&session, 999);
    try testing.expect(!try run.promptTurn(&session, threaded.io(), "invert it"));
    mock.stop();
    try testing.expectEqual(@as(usize, 0), mock.hits);
    try testing.expectEqual(@as(u8, 0), session.current().pixels[0]);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "\"Ann\"'s message was not answered — they left") != null);
}

test "pair chat: a guest's turn goes on while its sender is a guest, and its watch gives up once it leaves" {
    const a = testing.allocator;
    var cap = fixture.Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var r = rigMod.Rig{ .threaded = std.Io.Threaded.init(a, .{}) };
    try r.start();
    defer r.stop();
    const l = r.links();
    try r.host.admitLink(l[0], "s3cret", rigMod.code);
    try r.guest.joinLink(l[1], "s3cret");
    try r.waitFor(r.guest, .joined);
    var session = try fixture.testSession(a);
    defer session.deinit();
    session.pair.pairing = r.host;
    defer session.pair.pairing = null;
    session.pair.chat_share = true;
    pairChat.share(&session, r.host);
    const mock = try Mock.start("200 OK", plan_reply);
    defer mock.deinit();
    const base = try mock.base(a);
    defer a.free(base);
    session.llm_env = .{ .provider = "anthropic", .base_url = base, .api_key = "sk-ant-test-abort-0123456789" };

    asGuest(&session, l[0].id);
    try testing.expect(try run.promptTurn(&session, r.io(), "invert it"));
    mock.stop();
    try testing.expectEqual(@as(usize, 1), mock.hits);
    try testing.expectEqual(@as(u8, 255), session.current().pixels[0]);
    // The editor shows a picture the host does not share: the guest's turn carries none of it.
    try testing.expect(std.mem.indexOf(u8, mock.body.items, "\"type\":\"image\"") == null);

    asGuest(&session, l[0].id);
    var watch = guestTurn.Watch{ .session = &session, .io = r.io(), .inner = null };
    const w = watch.waiter();
    try testing.expect(!w.poll(w.ctx, 1));
    try testing.expect(r.host.removeGuest(rigMod.code) != null);
    try testing.expect(w.poll(w.ctx, 1));
    try testing.expectEqualStrings("they left", guestTurn.gone(&session).?);
    session.pair.chat_share = false;
    try testing.expectEqualStrings("the chat is no longer shared", guestTurn.gone(&session).?);
    r.host.leave();
    try testing.expectEqualStrings("the pairing ended", guestTurn.gone(&session).?);
    session.pair.turn_guest = false;
    try testing.expect(guestTurn.gone(&session) == null);
}
