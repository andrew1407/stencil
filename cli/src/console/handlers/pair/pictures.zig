//! The shared chat's pictures in the console (contracts/pair/pair-contract.md §6c): as host, what a
//! message carries and the files an answer wrote; as guest, its `/upload`s posted with its words and
//! each entry's pictures read from the host and saved under `stencil-pair-chat/<linkId>/`. Twin: pairChat.js.
const std = @import("std");
const pair = @import("../../../pair/pair.zig");
const logo = @import("../../../app/logo.zig");
const confine = @import("../../../safety/confine.zig");
const inert = @import("../../render/inert.zig");
const image = @import("../../../media/image.zig");
const Session = @import("../../session.zig").Session;

const Picture = pair.chat.Picture;
const caps: pair.config.Caps = .{};
pub const folder = "stencil-pair-chat";
/// The longest saved path: the folder, a link id at `link_id_max`, and `<entry>-<n>.<ext>`.
pub const path_max = folder.len + 1 + pair.config.link_id_max + 32;

const said = struct {
    const not_type = "'{s}' is not a PNG, JPEG or WebP picture — the shared chat takes only those; nothing was sent\n";
    const too_big = "'{s}' is over the shared chat's {d} MiB picture cap; nothing was sent\n";
    const too_many = "the shared chat takes at most {d} pictures with one message; nothing was sent\n";
    const too_wide = "'{s}' is over the shared chat's {d}×{d} picture size, or its size cannot be read; nothing was sent\n";
    const saved = "    picture: {s}\n";
    const gone = "    picture {d}: the host no longer holds it\n";
    const unread = "    picture {d}: not read ({s})\n";
};

/// What a turn's model reads for a guest's message of pictures alone.
pub const pictures_only = "(sent pictures without words)";

pub const Buf = [caps.maxChatImages]Picture;

/// The pictures this turn's message shows (§6c): a guest's as it sent them, else the host's staged
/// `/upload`s of the chat's types within the byte cap.
pub fn ofTurn(session: *Session, buf: *Buf) []const Picture {
    if (session.pair.turn_guest) return session.pair.turn_pictures;
    var n: usize = 0;
    for (session.liveAttachments()) |at| {
        if (n == buf.len) break;
        const t = pair.pictures.sniff(at.bytes) orelse continue;
        if (at.bytes.len > caps.maxChatImageBytes or !pair.pictures.sized(at.bytes, caps)) continue;
        buf[n] = .{ .type = t, .bytes = at.bytes };
        n += 1;
    }
    return buf[0..n];
}

/// What the console's line for a guest's message adds: how many pictures came with it.
pub fn countNote(buf: []u8, n: usize) []const u8 {
    if (n == 0) return "";
    return std.fmt.bufPrint(buf, " (with {d} picture{s})", .{ n, if (n == 1) "" else "s" }) catch "";
}

/// A file this turn's settled answer wrote — a result or a variant — read back within the byte cap,
/// to ride its entry (§6c: what the answer made); a type the chat does not carry is left out.
pub fn wrote(session: *Session, io: std.Io, path: []const u8) void {
    const s = &session.pair;
    if (s.chat_answered == 0 or s.results.items.len >= caps.maxChatImages) return;
    const bytes = std.Io.Dir.cwd().readFileAlloc(io, path, session.gpa, .limited(caps.maxChatImageBytes)) catch return;
    const t = pair.pictures.sniff(bytes) orelse return session.gpa.free(bytes);
    if (!pair.pictures.sized(bytes, caps)) return session.gpa.free(bytes);
    s.results.append(session.gpa, .{ .type = t, .bytes = bytes }) catch session.gpa.free(bytes);
}

/// `wrote` for a result saved at `path`, its extension filled from `fmt` as the writer fills it.
pub fn wroteResult(session: *Session, io: std.Io, path: []const u8, fmt: image.Format) void {
    if (image.extOf(path) != null) return wrote(session, io, path);
    var buf: [std.fs.max_path_bytes]u8 = undefined;
    wrote(session, io, std.fmt.bufPrint(&buf, "{s}.{s}", .{ path, fmt.ext() }) catch return);
}

/// The turn is over: its answer's pictures go out with it, and the session lets go of them.
pub fn turnEnd(session: *Session, p: ?*pair.Pairing) void {
    const s = &session.pair;
    if (p) |live| if (s.chat_answered != 0) live.chatPictures(s.chat_answered, s.results.items);
    s.dropResults(session.gpa);
    s.chat_answered = 0;
    s.turn_pictures = &.{};
}

/// As guest, a message as `POST /pair/chat` takes it: its words and its staged `/upload`s as
/// `{type, data}`; null when one may not go, said why, so nothing is sent.
pub fn postBody(session: *Session, text: []const u8) ?[]u8 {
    const gpa = session.gpa;
    const staged = session.liveAttachments();
    if (staged.len > caps.maxChatImages) return refuse(said.too_many, .{caps.maxChatImages});
    for (staged) |at| {
        var b: inert.Buf = undefined;
        if (pair.pictures.sniff(at.bytes) == null) return refuse(said.not_type, .{inert.name(&b, at.label)});
        if (at.bytes.len > caps.maxChatImageBytes) return refuse(said.too_big, .{ inert.name(&b, at.label), caps.maxChatImageBytes >> 20 });
        if (!pair.pictures.sized(at.bytes, caps)) return refuse(said.too_wide, .{ inert.name(&b, at.label), caps.maxChatImageSide, caps.maxChatImageSide });
    }
    var out: std.Io.Writer.Allocating = .init(gpa);
    defer out.deinit();
    var js: std.json.Stringify = .{ .writer = &out.writer };
    writeBody(gpa, &js, text, staged) catch return null;
    return out.toOwnedSlice() catch null;
}

fn refuse(comptime fmt: []const u8, args: anytype) ?[]u8 {
    logo.err(fmt, args);
    return null;
}

fn writeBody(gpa: std.mem.Allocator, js: *std.json.Stringify, text: []const u8, staged: anytype) !void {
    try js.beginObject();
    try js.objectField("text");
    try js.write(text);
    try js.objectField("images");
    try js.beginArray();
    for (staged) |at| {
        const data = try gpa.alloc(u8, std.base64.standard.Encoder.calcSize(at.bytes.len));
        defer gpa.free(data);
        _ = std.base64.standard.Encoder.encode(data, at.bytes);
        try js.write(.{ .type = pair.pictures.sniff(at.bytes).?.word(), .data = data });
    }
    try js.endArray();
    try js.endObject();
}

/// As guest, an entry's pictures: each read from the host with the current token and saved inside
/// the working directory, its path printed under the entry; one the host no longer holds says so.
/// False once a read was given up on (Ctrl-C): the host's chat is read no further at this boundary.
pub fn show(session: *Session, e: *const pair.guestChat.Event) bool {
    if (e.images.len == 0) return true;
    const c = session.findServer(session.pair.address()) orelse return true;
    const dir = session.pair.chat_dir orelse std.Io.Dir.cwd();
    var fb: [path_max]u8 = undefined;
    const into = pairingFolder(&fb, session.pair.address()) orelse return true;
    for (e.images, 1..) |img, n| {
        var rb: [64]u8 = undefined;
        var pb: [path_max]u8 = undefined;
        const route = std.fmt.bufPrint(&rb, "/pair/chat/images/{s}", .{img.id()}) catch continue;
        const path = std.fmt.bufPrint(&pb, "{s}/{d}-{d}.{s}", .{ into, e.id, n, img.type.ext() }) catch continue;
        const bytes = c.request(.GET, route, null, null) catch |err| {
            if (err == error.NotFound) logo.print(said.gone, .{n}) else logo.print(said.unread, .{ n, @errorName(err) });
            if (err == error.Cancelled) return false;
            continue;
        };
        defer session.gpa.free(bytes);
        if (bytes.len > caps.maxChatImageBytes) {
            logo.print(said.unread, .{ n, "TooLarge" });
            continue;
        }
        if (!pair.pictures.admits(img.type, bytes, caps)) {
            logo.print(said.gone, .{n});
            continue;
        }
        session.pair.saved.make(session.gpa, c.io, dir, path, bytes.len) catch continue;
        save(c.io, dir, path, img.type, bytes) catch |err| {
            logo.print(said.unread, .{ n, @errorName(err) });
            continue;
        };
        logo.print(said.saved, .{path});
    }
    return true;
}

/// One pairing's folder under `folder`, named by its link id, so a later pairing's entry ids never
/// write over an earlier one's pictures; null for an address that is no pair address.
pub fn pairingFolder(buf: *[path_max]u8, address: []const u8) ?[]const u8 {
    const scheme = pair.config.address_scheme ++ "://";
    if (!pair.isPairAddress(address) or address.len < scheme.len + pair.config.address_suffix.len) return null;
    const id = address[scheme.len .. address.len - pair.config.address_suffix.len];
    return std.fmt.bufPrint(buf, folder ++ "/{s}", .{id}) catch null;
}

/// Writes a picture at `path` inside `dir`, its folder made first, never through a link that leads
/// out of `dir`; bytes that are not the named type are refused.
pub fn save(io: std.Io, dir: std.Io.Dir, path: []const u8, t: pair.config.ImageType, bytes: []const u8) !void {
    if (!pair.pictures.signed(t, bytes)) return error.NotThatType;
    dir.createDirPath(io, std.fs.path.dirname(path) orelse folder) catch {};
    if (confine.escapes(io, dir, path)) return error.UnsafeOutputPath;
    try dir.writeFile(io, .{ .sub_path = path, .data = bytes });
}

/// The pictures a guest saved this session, oldest first: past `maxChatEntries` files or
/// `maxChatImageStore` bytes the oldest is deleted, so a host cannot fill the guest's disk.
pub const Saved = struct {
    const File = struct { path: [path_max]u8, len: usize, size: usize };
    files: std.ArrayList(File) = .empty,
    bytes: usize = 0,

    pub fn deinit(self: *Saved, gpa: std.mem.Allocator) void {
        self.files.deinit(gpa);
        self.* = .{};
    }

    /// Room for `size` bytes at `path` (at most `path_max` bytes), made before the file is written.
    pub fn make(self: *Saved, gpa: std.mem.Allocator, io: std.Io, dir: std.Io.Dir, path: []const u8, size: usize) !void {
        for (self.files.items, 0..) |f, i| if (std.mem.eql(u8, f.path[0..f.len], path)) {
            self.bytes -= f.size;
            _ = self.files.orderedRemove(i);
            break;
        };
        while (self.files.items.len != 0 and (self.files.items.len >= caps.maxChatEntries or self.bytes + size > caps.maxChatImageStore)) {
            const old = self.files.orderedRemove(0);
            self.bytes -= old.size;
            dir.deleteFile(io, old.path[0..old.len]) catch {};
        }
        var f = File{ .path = undefined, .len = path.len, .size = size };
        @memcpy(f.path[0..path.len], path);
        try self.files.append(gpa, f);
        self.bytes += size;
    }
};
