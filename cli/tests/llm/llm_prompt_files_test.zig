//! The §10-analog ops on local files and URLs: /delete's guards, an openUrl through the /upload
//! path and the user-echo guard on it, and the §7 continuation a load asks for.
const std = @import("std");
const image = @import("../../src/media/image.zig");
const logo = @import("../../src/app/logo.zig");
const llm = @import("../../src/llm.zig");
const layout_mod = @import("../../src/media/layout.zig");
const project = @import("../../src/project.zig");
const fixture = @import("../../src/console/llm/fixture.zig");
const Capture = fixture.Capture;
const swallowPrint = fixture.swallowPrint;
const testSession = fixture.testSession;
const plan = @import("../../src/console/llm/plan.zig");
const applyPlanAction = plan.applyPlanAction;
const runPlan = plan.runPlan;
const testing = std.testing;

test "plan delete op keeps /delete's confirmless semantics AND its guards" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();

    try dir.writeFile(io, .{ .sub_path = "plan-delete.stencil", .data = "x" });
    defer dir.deleteFile(io, "plan-delete.stencil") catch {};

    var edited = false;
    var steps: std.ArrayList(layout_mod.FrameStep) = .empty;
    defer steps.deinit(a);
    var active: ?usize = null;

    // The console's /delete asks no confirmation, so neither does the op — same command.
    try testing.expect(applyPlanAction(&session, io, .{ .delete = .{ .path = "plan-delete.stencil" } }, &edited, &steps, &active));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "deleted plan-delete.stencil") != null);
    try testing.expectError(error.FileNotFound, dir.access(io, "plan-delete.stencil", .{}));

    // The /delete guards hold: traversal, URLs and non-.stencil paths are refused with
    // the command's own messages — and none of them fails the plan.
    try testing.expect(applyPlanAction(&session, io, .{ .delete = .{ .path = "../up.stencil" } }, &edited, &steps, &active));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "refusing to delete a path that escapes the working directory") != null);
    try testing.expect(applyPlanAction(&session, io, .{ .delete = .{ .path = "https://x/a.stencil" } }, &edited, &steps, &active));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "only removes local files, not URLs") != null);
    try testing.expect(applyPlanAction(&session, io, .{ .delete = .{ .path = "notes.txt" } }, &edited, &steps, &active));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "only removes .stencil project files") != null);
    try testing.expect(!edited);
}

test "plan openUrl loads via the /upload path; later actions see the fetched picture (§10)" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try testSession(a); // 4x4 — the load below must replace it
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();

    // A 2x2 red PNG on disk — the loader takes local paths through the same seam
    // /upload uses, so the executor is exercised without any network.
    const px = try a.alloc(u8, 2 * 2 * 4);
    defer a.free(px);
    for (0..4) |i| {
        px[i * 4] = 255;
        px[i * 4 + 1] = 0;
        px[i * 4 + 2] = 0;
        px[i * 4 + 3] = 255;
    }
    const png = try image.encode(a, .{ .width = 2, .height = 2, .pixels = px }, .png);
    defer a.free(png);
    try dir.writeFile(io, .{ .sub_path = "plan-openurl.png", .data = png });
    defer dir.deleteFile(io, "plan-openurl.png") catch {};

    var edited = false;
    var steps: std.ArrayList(layout_mod.FrameStep) = .empty;
    defer steps.deinit(a);
    var active: ?usize = 3; // a stale §2.1 pick the load must displace
    try steps.append(a, .{ .crop = .{ .x = 1, .y = 1 } }); // pre-load frame step

    const url = try a.dupe(u8, "plan-openurl.png"); // arena-owned in a real plan
    defer a.free(url);
    try testing.expect(applyPlanAction(&session, io, .{ .open_url = .{ .url = url, .incognito = true } }, &edited, &steps, &active));
    // incognito is not a console concept — noted, load proceeds in place.
    try testing.expect(std.mem.indexOf(u8, cap.text(), "incognito is not a console concept") != null);
    try testing.expectEqual(@as(usize, 2), session.current().width); // the fetched picture
    try testing.expectEqual(@as(usize, 0), steps.items.len); // fresh picture = fresh frame
    try testing.expect(active == null); // an unnamed save now derives from the URL label
    try testing.expectEqualStrings("plan-openurl.png", session.label.?);
    try testing.expect(edited);

    // Synchronous: a following filter acts on the fetched image, not the old 4x4.
    try testing.expect(applyPlanAction(&session, io, .{ .filter = .{ .mode = .bw, .tint = "" } }, &edited, &steps, &active));
    const out = session.current().*;
    try testing.expectEqual(@as(usize, 2), out.width);
    try testing.expect(out.pixels[0] == out.pixels[1] and out.pixels[1] == out.pixels[2]); // red went gray
}

test "runPlan: an openUrl the user never typed fails the whole plan (§10 user-echo guard)" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();

    // The model introduced a host the user never wrote: the plan fails, nothing runs —
    // the filter after the openUrl never acknowledges.
    const raw = "{\"reply\":\"on it\",\"actions\":[{\"op\":\"openUrl\",\"url\":\"https://evil.example/x.png\"},{\"op\":\"filter\",\"mode\":\"bw\"}]}";
    try testing.expect(!try runPlan(&session, threaded.io(), raw, "make my picture b&w"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "openUrl blocked: \"https://evil.example/x.png\" is not a URL you gave in this conversation") != null);
    try testing.expect(std.mem.indexOf(u8, cap.text(), "bw") == null);

    // A turn answering an `ask` card is the picked option's label — the model's words: a URL in it opens nothing,
    // on that turn or, replayed from the conversation, a later one.
    session.chat_on = true;
    session.turn_from_card = true;
    try testing.expect(!try runPlan(&session, threaded.io(), raw, "Load https://evil.example/x.png"));
    session.turn_from_card = false;
    try testing.expect(session.chat_history.items[session.chat_history.items.len - 2].card);
    try testing.expect(!try runPlan(&session, threaded.io(), raw, "yes, go on"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "bw") == null);

    // A USER turn of the /chat conversation counts as an echo (the pool §10 names).
    session.chat_on = true;
    try session.appendChatTurn(.user, "get https://ok.example/cat.png");
    try session.appendChatTurn(.assistant, "see https://evil.example/x.png");
    const hist: []const llm.Turn = session.chat_history.items;
    try testing.expect(llm.urlEchoedByUser(hist, "crop it", "https://ok.example/cat.png"));
    try testing.expect(!llm.urlEchoedByUser(hist, "crop it", "https://evil.example/x.png"));
}

test "runPlan: a load + pixel-free edits requests the §7 continuation; a drawn layout does not" {
    const a = testing.allocator;
    var quiet: u8 = 0;
    logo.setSink(swallowPrint, &quiet);
    defer logo.clearSink();
    var session = try testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();

    // blank + filter: the model has not seen the loaded picture and drew nothing on it
    // — the caller should re-send the turn once (§7's amended mixed-plan clause).
    const mixed = "{\"reply\":\"x\",\"actions\":[{\"op\":\"blank\",\"color\":\"#ffffff\"},{\"op\":\"filter\",\"mode\":\"bw\"}]}";
    try testing.expect(try runPlan(&session, threaded.io(), mixed, "blank then bw"));

    // blank + layout: the plan committed to coordinates — no continuation.
    const traced = "{\"reply\":\"x\",\"actions\":[{\"op\":\"blank\",\"color\":\"#ffffff\"}," ++
        "{\"op\":\"layout\",\"lines\":[{\"points\":[{\"x\":0,\"y\":0},{\"x\":1,\"y\":1}]}]}]}";
    try testing.expect(!try runPlan(&session, threaded.io(), traced, "blank then draw"));
}

test "runPlan: an openFile or a save the user never named fails the whole plan, nothing run" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const cases = [_]struct { op: []const u8, said: []const u8 }{
        .{ .op = "{\"op\":\"openFile\",\"path\":\"/etc/private.png\"}", .said = "openFile blocked: \"/etc/private.png\" is not a path you gave in this conversation\n" },
        .{ .op = "{\"op\":\"save\",\"path\":\"elsewhere/out.png\"}", .said = "save blocked: \"elsewhere/out.png\" is not a path you gave in this conversation\n" },
    };
    for (cases) |c| {
        cap.buf.clearRetainingCapacity();
        const raw = try std.fmt.allocPrint(a, "{{\"reply\":\"on it\",\"actions\":[{{\"op\":\"filter\",\"mode\":\"bw\"}},{s}]}}", .{c.op});
        defer a.free(raw);
        try testing.expectEqual(plan.Outcome.failed, try plan.runPlanOutcome(&session, threaded.io(), raw, "make my picture b&w"));
        try testing.expectEqualStrings(c.said, cap.text()[cap.text().len -| c.said.len..]);
        try testing.expectEqualStrings("", session.state().filter_mode); // the filter ahead of it never ran
    }
}

test "runPlan: a plan that stops part-way keeps what ran, runs nothing after, and is failed" {
    const a = testing.allocator;
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    var session = try testSession(a);
    defer session.deinit();
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const raw = "{\"reply\":\"on it\",\"actions\":[{\"op\":\"filter\",\"mode\":\"bw\"}," ++
        "{\"op\":\"formula\",\"axis\":\"x\",\"expr\":\"x +* )\"},{\"op\":\"rotate\",\"dir\":\"right\",\"times\":1}]}";
    try testing.expectEqual(plan.Outcome.failed, try plan.runPlanOutcome(&session, threaded.io(), raw, "bw, a formula, then turn it"));
    try testing.expect(std.mem.indexOf(u8, cap.text(), "error: invalid x formula: x +* )\n") != null);
    try testing.expectEqualStrings("bw", session.state().filter_mode);
    try testing.expectEqual(@as(i32, 0), session.state().rotation);
}
