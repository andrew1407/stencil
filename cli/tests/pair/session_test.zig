// A whole pairing inside one process (contracts/pair/pair-contract.md §1, §5, §6, §6a): a host
// pairing and a guest pairing over a loopback link, the guest the ordinary server client over its
// tunnel. Proves the hello and its secret, the routes, the guest's caps and 403s, the live feed,
// the focus, and that every link, timer and byte is given back when either side leaves.
const std = @import("std");
const pair = @import("../../src/pair/pair.zig");
const server = @import("../../src/server/client.zig");
const testing = std.testing;

const rigMod = @import("rig.zig");
const Rig = rigMod.Rig;
const shareOne = rigMod.shareOne;

test "pair session: a guest joins by its secret and edits the host's project as any server client would" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const id = try shareOne(&r);
    r.host.setFocus(true, id, "Shared");
    const l = r.links();
    try r.host.admitLink(l[0], "s3cret");
    r.host.lock();
    r.host.host.?.guests.items[r.host.host.?.guests.items.len - 1].access = .edit; // as an edit invite leaves it
    r.host.unlock();
    try r.guest.joinLink(l[1], "s3cret");
    try r.waitFor(r.guest, .joined);
    const st = r.guest.status();
    try testing.expectEqualStrings("Host Mac", st.peerName());
    try testing.expect(pair.isPairAddress(st.address()));
    try testing.expectEqualStrings("Guest Box", r.host.status().guests()[0].name());

    var client = try server.connect(testing.allocator, r.io(), st.address(), null);
    defer client.deinit();
    const list = try client.listProjects();
    defer testing.allocator.free(list);
    try testing.expect(std.mem.indexOf(u8, list, "\"Shared\"") != null);
    try testing.expectEqual(@as(i64, 2), try client.getProjectVersion(id));
    const bytes = try client.downloadFile(id, "original");
    defer testing.allocator.free(bytes);
    try testing.expectEqualStrings("\x01\x02\x03", bytes);

    var feed = try server.EditConn.open(testing.allocator, r.io(), st.address(), client.token, "test");
    defer feed.deinit();
    try client.updateProject(id, "{\"lines\":[{\"a\":1}]}", 2);
    try testing.expectError(server.Error.Conflict, client.updateProject(id, "{}", 2));
    try testing.expectError(server.Error.HttpFailed, client.uploadFile(id, "original", "x", "png", 1, 1));
    try testing.expectEqual(@as(u32, 403), server.lastReject().?.status);
    var ev: ?server.Event = null;
    for (0..200) |_| {
        ev = try feed.poll();
        if (ev != null) break;
        try r.io().sleep(.fromMilliseconds(10), .awake);
    }
    var e = ev orelse return error.NoEvent;
    defer e.deinit(testing.allocator);
    try testing.expectEqual(@as(i64, 3), e.version);

    var f = pair.exchange.takeFocus(testing.allocator, st.address()) orelse return error.NoFocus;
    defer f.deinit(testing.allocator);
    try testing.expectEqualStrings(id, f.project_id.?);

    r.host.lock();
    const charged = r.host.host.?.store.charged.total;
    r.host.unlock();
    try testing.expect(charged > 0);
    r.host.leave();
    try r.waitFor(r.guest, .ended);
    try testing.expectEqual(pair.config.Close.leaving, r.guest.status().end_code);
    try testing.expectError(server.Error.HttpFailed, client.listProjects());
}

test "pair session: a wrong secret is refused before the guest reaches a route" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const l = r.links();
    try r.host.admitLink(l[0], "right");
    try r.guest.joinLink(l[1], "wrong");
    try r.waitFor(r.guest, .ended);
    try testing.expectEqual(pair.config.Close.badSecret, r.guest.status().end_code);
    try testing.expectEqual(@as(usize, 0), r.host.status().guests().len);
}

test "pair session: the host's own editor is a guest of its responder, uncharged" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const st = r.host.status();
    try testing.expectEqual(pair.pairing.State.hosting, st.state);
    var client = try server.connect(testing.allocator, r.io(), st.address(), null);
    defer client.deinit();
    const new_id = try client.createProject("Mine", "");
    defer testing.allocator.free(new_id);
    try client.uploadFile(new_id, "original", "\x05", "png", 2, 2);
    try client.uploadFile(new_id, "original", "\x06", "png", 2, 2);
    r.host.lock();
    defer r.host.unlock();
    try testing.expectEqual(@as(usize, 0), r.host.host.?.store.charged.total);
    try testing.expectEqual(@as(i64, 2), r.host.host.?.store.get(new_id).?.record.version);
}

fn waitAccess(r: *Rig, want: pair.config.Access) !void {
    const t0 = std.Io.Clock.now(.awake, r.io()).toMilliseconds();
    while (r.guest.status().access != want) {
        if (std.Io.Clock.now(.awake, r.io()).toMilliseconds() - t0 > 5000) return error.Timeout;
        try r.io().sleep(.fromMilliseconds(10), .awake);
    }
}

test "pair session: a viewer reads, its writes are refused, and the host's change of its access reaches it alone" {
    var r = Rig{ .threaded = std.Io.Threaded.init(testing.allocator, .{}) };
    try r.start();
    defer r.stop();
    const id = try shareOne(&r);
    const l = r.links();
    try r.host.admitLink(l[0], "s3cret");
    r.host.lock();
    r.host.host.?.guests.items[r.host.host.?.guests.items.len - 1].access = .view; // as a view invite leaves it
    r.host.unlock();
    try r.guest.joinLink(l[1], "s3cret");
    try r.waitFor(r.guest, .joined);
    try testing.expectEqual(pair.config.Access.view, r.guest.status().access);
    try testing.expectEqual(pair.config.Access.view, r.host.status().guests()[0].access);
    var client = try server.connect(testing.allocator, r.io(), r.guest.status().address(), null);
    defer client.deinit();
    const list = try client.listProjects();
    testing.allocator.free(list);
    try testing.expectError(server.Error.HttpFailed, client.updateProject(id, "{\"lines\":[]}", 2));
    try testing.expectEqual(@as(u32, 403), server.lastReject().?.status);
    try testing.expectEqual(@as(i64, 2), try client.getProjectVersion(id));
    try testing.expect(r.host.guestAccess(1, .edit));
    try waitAccess(&r, .edit);
    try client.updateProject(id, "{\"lines\":[]}", 2);
    try testing.expect(!r.host.guestAccess(2, .view));
}
