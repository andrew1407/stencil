//! `@fit` on every CLI walker of the op stream: the one-shot run, its rewind, the console's
//! `/script`, `--script-plan` and both `--script-emit` targets. The fit moves the page label and
//! the session's pick only: a cm length resolves at 96 dpi under every fit.
const std = @import("std");
const testing = std.testing;

const console = @import("../../src/console.zig");
const emit = @import("../../src/script/emit.zig");
const common = @import("../../src/script/emit/common.zig");
const image = @import("../../src/media/image.zig");
const logo = @import("../../src/app/logo.zig");
const run = @import("../../src/script/run.zig");
const scriptCore = @import("../../src/script/core.zig");
const sequence = @import("../../src/script/plan/sequence.zig");
const runPlan = @import("../../src/console/llm/plan.zig").runPlan;
const expectSame = @import("replay.zig").expectSame;

const head = "@source ../common/samples/sample.png:\n"; // 16x12
const placed = "@fit place-portrait bottom-left; ";

fn widthOf(io: std.Io, path: []const u8) !usize {
    const bytes = try std.Io.Dir.cwd().readFileAlloc(io, path, testing.allocator, .limited(4 << 20));
    defer testing.allocator.free(bytes);
    var img = try image.decode(testing.allocator, bytes);
    defer img.deinit(testing.allocator);
    return img.width;
}

fn runWidth(io: std.Io, body: []const u8) !usize {
    const dir = std.Io.Dir.cwd();
    const stc = "stencil_fit_run.stc";
    const out = "stencil_fit_run.png";
    const text = try testing.allocator.print(head ++ "{s}; @save " ++ out ++ "\n", .{body});
    defer testing.allocator.free(text);
    try dir.writeFile(io, .{ .sub_path = stc, .data = text });
    defer dir.deleteFile(io, stc) catch {};
    defer dir.deleteFile(io, out) catch {};
    try run.run(testing.allocator, io, .{}, stc);
    return widthOf(io, out);
}

test "--script crops a cm inset at 96 dpi under every fit, an @undo replay included" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    // 0.1cm at 96 dpi is 3.78px, so 4px go from the 16px width.
    try testing.expectEqual(@as(usize, 12), try runWidth(io, "@crop x1=0.1cm"));
    try testing.expectEqual(@as(usize, 12), try runWidth(io, placed ++ "@crop x1=0.1cm"));
    try testing.expectEqual(@as(usize, 12), try runWidth(io, "@fit fit-landscape; @crop x1=0.1cm"));
    try testing.expectEqual(@as(usize, 12), try runWidth(io, placed ++ "@crop x1=0.1cm; @fit crop; @filter bw; @undo"));
}

test "--script-plan under a fit replays to what --script saves" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    try expectSame(threaded.io(), head, placed ++ "@crop 0.1cm; @use line red 1px; @line (1,1) (6,4)");
}

fn planJson(text: []const u8, dims: ?sequence.Dims) ![]u8 {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var s = try scriptCore.Script.parse(text);
    defer s.deinit();
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    var env: sequence.Env = .{ .io = threaded.io() };
    const plans = try sequence.build(arena.allocator(), &env, s, s.block(0).?, "a.png", dims);
    return std.json.Stringify.valueAlloc(testing.allocator, plans, .{});
}

test "--script-plan writes a @fit as a pageFit action and the same cm crop px, sized or not" {
    for ([_]?sequence.Dims{ null, .{ .w = 800, .h = 600 } }) |dims| {
        const plain = try planJson("@source a.png:\n  @crop x1=1cm\n", dims);
        defer testing.allocator.free(plain);
        const fitted = try planJson("@source a.png:\n  @fit fit-landscape top-left\n  @crop x1=1cm\n", dims);
        defer testing.allocator.free(fitted);
        const fit_action = "{\"op\":\"pageFit\",\"fit\":\"fitLandscape\"},";
        const at = std.mem.indexOf(u8, fitted, fit_action).?; // no anchor beside a non-place fit
        const rest = try std.mem.concat(testing.allocator, u8, &.{ fitted[0..at], fitted[at + fit_action.len ..] });
        defer testing.allocator.free(rest);
        try testing.expectEqualStrings(plain, rest);
    }
    const placed_plan = try planJson("@source a.png:\n  @fit place-portrait bottom-left\n", null);
    defer testing.allocator.free(placed_plan);
    try testing.expectEqualStrings("[[{\"op\":\"openFile\",\"path\":\"a.png\"},{\"op\":\"pageFit\",\"fit\":\"placePortrait\",\"anchor\":\"bottomLeft\"}]]", placed_plan);
}

test "--script-plan names the block's fit beside a @page-anchor, and refuses one with no fit before it" {
    const moved = try planJson("@source a.png:\n  @page-fit place-landscape\n  @page-anchor bottom-center\n", null);
    defer testing.allocator.free(moved);
    try testing.expectEqualStrings("[[{\"op\":\"openFile\",\"path\":\"a.png\"},{\"op\":\"pageFit\",\"fit\":\"placeLandscape\"},{\"op\":\"pageFit\",\"fit\":\"placeLandscape\",\"anchor\":\"bottomCenter\"}]]", moved);
    try testing.expectError(error.PlanRefused, planJson("@source a.png:\n  @page-anchor top-left\n", null));
}

fn quiet(_: *anyopaque, _: []const u8) void {}

test "the console's /script hands its last fit to the session; the crop and label say so" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var unused: u8 = 0;
    logo.setSink(quiet, &unused);
    defer logo.clearSink();
    var session: console.Session = .{ .gpa = testing.allocator };
    defer session.deinit();
    _ = try console.handle(&session, io, "/upload ../common/samples/sample.png");
    const before = try session.pageFormatLabel();
    defer testing.allocator.free(before);
    _ = try console.handle(&session, io, "/script @fit place-portrait bottom-left; @crop x1=0.1cm");
    try testing.expectEqual(@as(usize, 12), session.current().width);
    try testing.expectEqualStrings("placePortrait", session.page_fit);
    try testing.expectEqualStrings("bottomLeft", session.page_anchor);
    const after = try session.pageFormatLabel();
    defer testing.allocator.free(after);
    try testing.expect(std.mem.endsWith(u8, after, " placePortrait") and !std.mem.eql(u8, before, after));
    _ = try console.handle(&session, io, "/script @fit fit-landscape");
    try testing.expectEqualStrings("fitLandscape", session.page_fit);
    try testing.expectEqualStrings("bottomLeft", session.page_anchor);
}

test "a plan's pageFit sets the session fit as /fit does; a missing anchor keeps the current one" {
    var threaded = std.Io.Threaded.init(testing.allocator, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var unused: u8 = 0;
    logo.setSink(quiet, &unused);
    defer logo.clearSink();
    var session: console.Session = .{ .gpa = testing.allocator };
    defer session.deinit();
    _ = try console.handle(&session, io, "/upload ../common/samples/sample.png");
    _ = try runPlan(&session, io, "{\"version\":1,\"reply\":\"ok\",\"actions\":[{\"op\":\"pageFit\",\"fit\":\"placeLandscape\",\"anchor\":\"topRight\"}]}", "");
    try testing.expectEqualStrings("placeLandscape", session.page_fit);
    try testing.expectEqualStrings("topRight", session.page_anchor);
    _ = try runPlan(&session, io, "{\"version\":1,\"reply\":\"ok\",\"actions\":[{\"op\":\"pageFit\",\"fit\":\"fitPortrait\"}]}", "");
    try testing.expectEqualStrings("fitPortrait", session.page_fit);
    try testing.expectEqualStrings("topRight", session.page_anchor);
    try testing.expectEqual(@as(usize, 16), session.current().width);
}

fn emitted(target: emit.Target, text: []const u8) ![]u8 {
    var s = try scriptCore.Script.parse(text);
    defer s.deinit();
    var bad: common.Refusal = .{};
    return emit.renderAlloc(testing.allocator, s, target, "a.stc", &bad);
}

test "--script-emit writes a fit as the facade's setters and pystencil's set_page_fit" {
    const src = "@source https://e.example/a.png:\n  @fit place-portrait BOTTOM-LEFT\n  @fit fit-landscape\n";
    const js = try emitted(.js, src);
    defer testing.allocator.free(js);
    try testing.expect(std.mem.indexOf(u8, js, "stencil.pageAnchor = 'bottomLeft';\nstencil.pageFit = 'placePortrait';\n") != null);
    try testing.expect(std.mem.indexOf(u8, js, ";\nstencil.pageFit = 'fitLandscape';\n") != null);
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, js, "pageAnchor"));
    const py = try emitted(.py, src);
    defer testing.allocator.free(py);
    try testing.expect(std.mem.indexOf(u8, py, "editor.set_page_fit(\"placePortrait\", \"bottomLeft\")\n") != null);
    try testing.expect(std.mem.indexOf(u8, py, "editor.set_page_fit(\"fitLandscape\")\n") != null);
    try testing.expect(std.mem.indexOf(u8, py, "elif unit == \"cm\": px = value * PX_PER_CM") != null);
}
