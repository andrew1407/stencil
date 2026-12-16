//! A viewer guest's console on its host's project (contracts/pair/pair-contract.md §6b): no command,
//! script or push edits it, each saying why, and once the host makes it an editor they all work.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const remoteEvents = @import("../../src/console/remoteEvents.zig");
const guest = @import("pair_guest_test.zig");
const pairRig = @import("../pair/rig.zig");
const Capture = @import("console_harness.zig").Capture;
const testing = std.testing;

const reason = "You joined Host Mac as a viewer, so nothing was changed";

fn hostVersion(r: *guest.Rig) i64 {
    r.host.lock();
    defer r.host.unlock();
    return r.host.host.?.store.get("p1").?.record.version;
}

fn madeViewer(s: *console.Session) bool {
    return s.pair.access_seen == .view;
}

/// Runs `line`; true when it was refused with the viewer's reason.
fn refused(r: *guest.Rig, io: std.Io, cap: *Capture, line: []const u8) !bool {
    cap.buf.clearRetainingCapacity();
    _ = try console.handle(&r.session, io, line);
    return std.mem.indexOf(u8, cap.text(), reason) != null;
}

test "pair viewer: '/rotate', a '/script' and every other edit change nothing on the host's project and say why" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = guest.Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, guest.followed);
    const version = hostVersion(&r);
    const layout = try r.session.currentLayoutJson();
    defer a.free(layout);
    const states = r.session.stateCount();

    const edits = [_][]const u8{ "/rotate 1", "/script @line (0,0) (1,1)", "/crop 50%", "/flip", "/filter bw", "/undo", "/reset", "/blank 8 6 white", "/formula x x*2", "/format A4", "/rename Mine", "/project-color red", "/project-description notes", "/save" };
    for (edits) |line| {
        if (!try refused(&r, io, &cap, line)) {
            std.debug.print("not refused: {s}\n", .{line});
            return error.TestUnexpectedResult;
        }
    }
    const after = try r.session.currentLayoutJson();
    defer a.free(after);
    try testing.expectEqualStrings(layout, after);
    try testing.expectEqual(states, r.session.stateCount());
    try testing.expectEqual(@as(i32, 0), r.session.state().rotation);
    try testing.expectEqual(@as(usize, 4), r.session.current().width);
    try testing.expectEqualStrings("Shared", r.session.label.?);
    try testing.expect(!r.session.dirty);
    cap.buf.clearRetainingCapacity();
    remoteEvents.flushSync(&r.session, false);
    try testing.expectEqualStrings("", cap.text());
    try testing.expectEqual(version, hostVersion(&r));

    // Looking is no edit: a bare listing and a local copy go through, and the copy queues no push.
    try testing.expect(!try refused(&r, io, &cap, "/formula"));
    try testing.expect(!try refused(&r, io, &cap, "/status"));
    remoteEvents.markDirty(&r.session);
    try testing.expect(!r.session.dirty);
}

test "pair viewer: once the host makes it an editor '/rotate' and a '/script' edit and reach the host, and stop when it views again" {
    const a = testing.allocator;
    var threaded = std.Io.Threaded.init(a, .{});
    defer threaded.deinit();
    const io = threaded.io();
    var r = guest.Rig{ .host = try pair.Pairing.create(a, io, "Host Mac", .{}), .session = .{ .gpa = a } };
    defer r.host.destroy();
    defer r.session.deinit();
    defer pairRig.endHost(r.host);
    var cap = Capture.init(a);
    defer cap.deinit();
    cap.install();
    defer logo.clearSink();
    try r.start(io);
    try r.until(io, guest.followed);
    try testing.expect(try refused(&r, io, &cap, "/rotate 1"));
    const version = hostVersion(&r);

    try testing.expect(r.host.guestAccess(pairRig.code, .edit) != null);
    try r.until(io, guest.madeEditor);
    try testing.expect(!try refused(&r, io, &cap, "/rotate 1"));
    try testing.expectEqual(@as(i32, 1), r.session.state().rotation);
    try testing.expectEqual(@as(usize, 3), r.session.current().width);
    try testing.expect(!try refused(&r, io, &cap, "/script @line (0,0) (1,1)"));
    try testing.expect(std.mem.indexOf(u8, r.session.state().lines(), "points") != null);
    try testing.expect(r.session.dirty);
    remoteEvents.flushSync(&r.session, false);
    try testing.expect(hostVersion(&r) > version);

    try testing.expect(r.host.guestAccess(pairRig.code, .view) != null);
    try r.until(io, madeViewer);
    try testing.expect(try refused(&r, io, &cap, "/rotate 1"));
    try testing.expectEqual(@as(i32, 1), r.session.state().rotation);
}
