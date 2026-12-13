//! The server's JSON answers read back: the error body, a project found by name, the owned project
//! list, one project's string fields, and wrong-typed answers to every reader. A minted token, a
//! created project's id and a project's version are read from the corpus answers (corpus_test.zig).
const std = @import("std");
const Error = @import("../../src/server/errors.zig").Error;
const parse = @import("../../src/server/parse.zig");
const findIdByName = parse.findIdByName;
const findProjectByRef = parse.findProjectByRef;
const freeProjectList = parse.freeProjectList;
const parseErrorMessage = parse.parseErrorMessage;
const parseProjectId = parse.parseProjectId;
const parseProjectList = parse.parseProjectList;
const parseProjectStringField = @import("../../src/server/meta.zig").parseProjectStringField;
const parseToken = parse.parseToken;
const testing = std.testing;

test "parseErrorMessage reads the server's error body, null for other shapes" {
    const a = testing.allocator;
    const msg = parseErrorMessage(a, "{\"code\":\"unauthorized\",\"message\":\"admin token required to issue tokens\"}").?;
    defer a.free(msg);
    try testing.expectEqualStrings("admin token required to issue tokens", msg);

    try testing.expect(parseErrorMessage(a, "not json") == null);
    try testing.expect(parseErrorMessage(a, "{\"code\":\"x\"}") == null); // no message field
}

test "findProjectByRef captures id, name + version" {
    const a = testing.allocator;
    const list =
        "{\"projects\":[{\"id\":\"p_1_a\",\"name\":\"Alpha\",\"version\":4},{\"id\":\"p_2_b\",\"name\":\"Beta\",\"version\":9}]}";
    const ref = (try findProjectByRef(a, list, "beta")).?;
    defer ref.deinit(a);
    try testing.expectEqualStrings("p_2_b", ref.id);
    try testing.expectEqualStrings("Beta", ref.name);
    try testing.expectEqual(@as(i64, 9), ref.version);
    try testing.expect((try findProjectByRef(a, list, "missing")) == null);
}

test "parseProjectList yields owned name/size/updatedAt/color records" {
    const a = testing.allocator;
    const body =
        "{\"projects\":[{\"id\":\"p1\",\"name\":\"Alpha\",\"imageW\":800,\"imageH\":600,\"updatedAt\":1700000000000,\"expiresAt\":1700009999000,\"color\":\"#ff5623\",\"description\":\"lead shot\"}," ++
        "{\"id\":\"p2\",\"name\":\"Beta\",\"imageW\":1024,\"imageH\":768,\"updatedAt\":0}]}";
    const items = try parseProjectList(a, body);
    defer freeProjectList(a, items);
    try testing.expectEqual(@as(usize, 2), items.len);
    try testing.expectEqualStrings("Alpha", items[0].name);
    try testing.expectEqual(@as(i64, 800), items[0].w);
    try testing.expectEqual(@as(i64, 600), items[0].h);
    try testing.expectEqual(@as(i64, 1700000000000), items[0].updated_at);
    try testing.expectEqual(@as(i64, 1700009999000), items[0].expires_at);
    try testing.expectEqualStrings("#ff5623", items[0].color);
    try testing.expectEqualStrings("lead shot", items[0].description);
    try testing.expectEqualStrings("Beta", items[1].name);
    try testing.expectEqual(@as(i64, 0), items[1].expires_at); // no expiry → 0 (never)
    try testing.expectEqualStrings("", items[1].color); // no custom colour → empty
    try testing.expectEqualStrings("", items[1].description); // no description → empty

    // An empty list parses to an empty (non-null) slice.
    const none = try parseProjectList(a, "{\"projects\":[]}");
    defer freeProjectList(a, none);
    try testing.expectEqual(@as(usize, 0), none.len);
}

test "parseProjectStringField reads one project field, empty when absent" {
    const a = testing.allocator;
    const body = "{\"project\":{\"id\":\"p_1\",\"name\":\"N\",\"color\":\"#7c3aed\",\"blankColor\":\"#fff\",\"description\":\"a caption\"}}";
    for ([_][2][]const u8{
        .{ "color", "#7c3aed" },
        .{ "blankColor", "#fff" },
        .{ "description", "a caption" },
    }) |c| {
        const got = try parseProjectStringField(a, body, c[0]);
        defer a.free(got);
        try testing.expectEqualStrings(c[1], got);
    }

    const none = try parseProjectStringField(a, "{\"project\":{\"id\":\"p_1\",\"name\":\"N\"}}", "color");
    defer a.free(none);
    try testing.expectEqualStrings("", none);

    try testing.expectError(Error.BadResponse, parseProjectStringField(a, "{\"nope\":1}", "color"));
}

test "findIdByName matches case-insensitively, else null" {
    const a = testing.allocator;
    const body =
        "{\"projects\":[{\"id\":\"p_1_a\",\"name\":\"Alpha\"},{\"id\":\"p_2_b\",\"name\":\"Beta\"}]}";
    const id = (try findIdByName(a, body, "beta")).?;
    defer a.free(id);
    try testing.expectEqualStrings("p_2_b", id);

    try testing.expect((try findIdByName(a, body, "missing")) == null);
}

test "findProjectByRef: an id wins over a project another guest named after it" {
    const a = testing.allocator;
    const list = "{\"projects\":[{\"id\":\"p_9_z\",\"name\":\"p_1_a\",\"version\":2},{\"id\":\"p_1_a\",\"name\":\"Alpha\",\"version\":4}]}";
    const ref = (try findProjectByRef(a, list, "p_1_a")).?;
    defer ref.deinit(a);
    try testing.expectEqualStrings("p_1_a", ref.id);
    try testing.expectEqualStrings("Alpha", ref.name);
}

test "a wrong-typed answer is a bad response, whichever reader meets it" {
    const a = testing.allocator;
    for ([_][]const u8{ "[]", "null", "{\"token\":7}", "{\"token\":null}", "{}", "not json" }) |body|
        try testing.expectError(Error.BadResponse, parseToken(a, body));
    for ([_][]const u8{ "[]", "{\"id\":7}", "{\"id\":null}", "{}" }) |body|
        try testing.expectError(Error.BadResponse, parseProjectId(a, body));
    for ([_][]const u8{ "[]", "{\"projects\":{}}", "{\"projects\":[7]}", "{\"projects\":[{\"id\":1,\"name\":\"N\"}]}", "{\"projects\":[{\"id\":\"p\",\"name\":null}]}", "{\"projects\":[{\"id\":\"p\",\"name\":\"N\",\"version\":\"x\"}]}" }) |body|
        try testing.expectError(Error.BadResponse, findProjectByRef(a, body, "N"));
    for ([_][]const u8{ "[]", "{\"projects\":7}", "{\"projects\":[{\"name\":7}]}", "{\"projects\":[{\"name\":\"N\",\"imageW\":\"wide\"}]}", "{\"projects\":[{\"keywords\":[1]}]}" }) |body|
        try testing.expectError(Error.BadResponse, parseProjectList(a, body));
}
