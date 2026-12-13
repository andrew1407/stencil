// Walks the shared user-echo corpus (common/fixtures/llm/userEcho/cases.json) through the guards the
// console's plan runner calls: urlEchoedByUser for a `url` case, pathEchoedByUser for a `path` one.
const std = @import("std");
const llm = @import("../../src/llm.zig");
const fx = @import("../fixture_corpus.zig");

test "user-echo corpus: a value is echoed only as a whole word of the user's text" {
    var w = fx.Walk.start();
    defer w.stop();
    for (try w.cases("llm/userEcho/cases.json")) |case| {
        const name = fx.memberStr(case, "name").?;
        const text = fx.memberStr(case, "text").?;
        const value = fx.memberStr(case, "value").?;
        const want = fx.member(case, "echoed").?.bool;
        const url = std.mem.eql(u8, fx.memberStr(case, "kind").?, "url");
        w.walked += 1;
        // The current turn and an earlier turn of the user's own are read alike.
        const earlier = [_]llm.Turn{.{ .role = .user, .text = text }};
        const now = if (url) llm.urlEchoedByUser(&.{}, text, value) else llm.pathEchoedByUser(&.{}, text, value);
        const before = if (url) llm.urlEchoedByUser(&earlier, "go on", value) else llm.pathEchoedByUser(&earlier, "go on", value);
        if (now != want or before != want)
            w.fail("user echo '{s}': want {}, this turn {}, an earlier turn {}\n", .{ name, want, now, before });
    }
    try w.report("userEcho");
}

test "user echo: only the user's own turns are read" {
    const url = "https://a.example/cat.png";
    const said = "load https://a.example/cat.png please";
    try std.testing.expect(!llm.urlEchoedByUser(&[_]llm.Turn{.{ .role = .assistant, .text = said }}, "crop it", url));
    try std.testing.expect(!llm.urlEchoedByUser(&[_]llm.Turn{.{ .role = .user, .peer = true, .text = said }}, "crop it", url));
    try std.testing.expect(!llm.pathEchoedByUser(&[_]llm.Turn{.{ .role = .user, .peer = true, .text = "save to ~/Downloads" }}, "ok", "~/Downloads/a.png"));
    // A turn read back from a saved chat is whoever wrote the file, not this session's user.
    try std.testing.expect(!llm.urlEchoedByUser(&[_]llm.Turn{.{ .role = .user, .restored = true, .text = said }}, "crop it", url));
    // Nor is a turn made of the labels the user picked at an `ask` card: the model wrote them.
    try std.testing.expect(!llm.urlEchoedByUser(&[_]llm.Turn{.{ .role = .user, .card = true, .text = said }}, "crop it", url));
    try std.testing.expect(!llm.pathEchoedByUser(&[_]llm.Turn{.{ .role = .user, .restored = true, .text = "open ~/.ssh/known_hosts.png" }}, "ok", "~/.ssh/known_hosts.png"));
    try std.testing.expect(llm.urlEchoedByUser(&[_]llm.Turn{.{ .role = .user, .text = said }}, "crop it", url));
}
