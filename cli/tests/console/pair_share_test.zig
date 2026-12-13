//! A console host's shared picture (contracts/pair/pair-contract.md §6a): a share the host cannot
//! store is said once and leaves nothing behind, and a guest's edit pulled into the editor is the
//! shared project's own picture, never shared again as a new one.
const std = @import("std");
const console = @import("../../src/console.zig");
const logo = @import("../../src/app/logo.zig");
const pair = @import("../../src/pair/pair.zig");
const remoteEvents = @import("../../src/console/remoteEvents.zig");
const boundary = @import("../../src/console/handlers/pair/boundary.zig");
const Capture = @import("console_harness.zig").Capture;
const Deadline = @import("../pair/rig.zig").Deadline;
const testing = std.testing;

fn shared(p: *pair.Pairing) usize {
    p.lock();
    defer p.unlock();
    return p.host.?.store.entries.count();
}

test "pair host: a share that fails is said once and unshared, and '/pair lead' tries it again" {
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
    _ = try console.handle(&session, io, "/pair host");
    const p = session.pair.pairing.?;
    p.lock();
    p.host.?.store.caps.maxRecordSide = 8; // the create is taken, the 40x30 picture refused
    p.unlock();
    _ = try console.handle(&session, io, "/blank 40 30 white");
    for (0..3) |_| _ = boundary.poll(&session, io);
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, cap.text(), "error: pairing: "));
    try testing.expect(!session.hasRemote() and !session.sync);
    try testing.expectEqual(@as(usize, 0), shared(p));

    p.lock();
    p.host.?.store.caps.maxRecordSide = (pair.config.Caps{}).maxRecordSide;
    p.unlock();
    _ = try console.handle(&session, io, "/pair lead on");
    try testing.expect(session.hasRemote() and pair.isPairAddress(session.remote_url.?));
    try testing.expectEqual(@as(usize, 1), shared(p));
}

fn versionOf(p: *pair.Pairing, id: []const u8) i64 {
    p.lock();
    defer p.unlock();
    return p.host.?.store.get(id).?.record.version;
}

test "pair host: a guest's edit pulled into the editor is not shared again as a new picture" {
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
    _ = try console.handle(&session, io, "/blank 40 30 white");
    _ = try console.handle(&session, io, "/pair host");
    const p = session.pair.pairing.?;
    const id = try a.dupe(u8, session.remote_id.?);
    defer a.free(id);

    // Another editor's layout over the same project, as a guest's PUT lands it.
    const client = session.findServer(session.remote_url.?).?;
    try client.updateProject(id, "{\"lines\":[]}", versionOf(p, id));
    const d = Deadline.start(io, 5000);
    while (std.mem.indexOf(u8, cap.text(), "pulled \"blank\"") == null) {
        _ = remoteEvents.pollEvents(&session, io);
        try d.tick();
    }
    const pulled = versionOf(p, id);
    for (0..3) |_| _ = remoteEvents.pollEvents(&session, io);
    try testing.expectEqual(pulled, versionOf(p, id));
    try testing.expectEqual(@as(usize, 1), std.mem.count(u8, cap.text(), "pulled \"blank\""));
}
