//! Server verbs with no server through console.handle: a graceful no-op, and "there are none"
//! as an answer to a listing but a refusal of an action.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

/// What the console says to `line` in a session with no server.
fn said(cap: *Capture, session: *console.Session, io: std.Io, line: []const u8) ![]const u8 {
    cap.buf.clearRetainingCapacity();
    try testing.expect(!try console.handle(session, io, line));
    try testing.expect(!session.hasRemote());
    return cap.text();
}

test "console: /project-color and the keyword verbs with no server say so and touch no network" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var session = console.Session{ .gpa = a };
    defer session.deinit();
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();

    const no_project = "error: no active server project — '/fetch <name>' first\n";
    try testing.expectEqualStrings(no_project, try said(&cap, &session, io, "/project-color"));
    try testing.expectEqualStrings(no_project, try said(&cap, &session, io, "/project-color #ff5623"));
    // A listing answers plainly, an edit is refused (the rule the next test names), bare or not.
    const no_server = "no server connections — use '/connect <url>'\n";
    for ([_][]const u8{ "/keywords MyProject", "/keywords-search cat dog" }) |line|
        try testing.expectEqualStrings(no_server, try said(&cap, &session, io, line));
    for ([_][]const u8{ "/keywords-add MyProject cat", "/keywords-del [\"a\",\"b\"] cat dog", "/keywords-add" }) |line|
        try testing.expectEqualStrings("error: " ++ no_server, try said(&cap, &session, io, line));
}

test "console: 'there are none' is an answer for a listing, a refusal for an action" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();

    var session = console.Session{ .gpa = a };
    defer session.deinit();

    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();

    // A listing command truthfully answering "there are none" carries no severity…
    _ = try console.handle(&session, io, "/connections");
    try testing.expectEqualStrings("no server connections — use '/connect <url>'\n", cap.text());

    // …while a command that tried to act and could not is an error, same wording.
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&session, io, "/disconnect");
    try testing.expectEqualStrings("error: no server connections — use '/connect <url>'\n", cap.text());
}
