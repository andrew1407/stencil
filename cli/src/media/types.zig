//! What the CLI counts as video, and how a format token is normalised — parsed from the
//! canonical shared JSON (common/config/mediaTypes.json, embedded at build time), the one
//! asset the browser, extension and desktop read for the same questions. Follows theme.zig:
//! parsed lazily on first use (std.json needs an allocator comptime can't provide) into static
//! storage; the strings slice into the embedded JSON, and the CLI is single-threaded.
const std = @import("std");

const media_types_json = @embedFile("mediaTypes.json");

var loaded: bool = false;
var json_scratch: [32 * 1024]u8 = undefined;

var video_storage: [32][]const u8 = undefined;
var video_list: []const []const u8 = &.{};
var video_text: [32 * 8]u8 = undefined; // the extensions rewritten WITH their leading dot
var animated_storage: [4][]const u8 = undefined;
var animated_list: []const []const u8 = &.{};
var animated_text: [4 * 8]u8 = undefined;
var norm_storage: [8][2][]const u8 = undefined;
var norm_list: []const [2][]const u8 = &.{};
var ext_min: usize = 0;
var ext_max: usize = 0;
var image_prefix: []const u8 = "";
var video_prefix: []const u8 = "";
var project_storage: [16][2][]const u8 = undefined;
var project_list: []const [2][]const u8 = &.{};
var project_text: [16 * 16]u8 = undefined; // the `image/<ext>` types no override names
var project_fallback: []const u8 = "";

/// The video extensions THIS surface recognises — `surfaces.cli.video`, rewritten with the leading dot
/// looksLikeVideo matches. NOT `video.extensions`: converging the surfaces is a behaviour change.
pub fn videoExts() []const []const u8 {
    load();
    return video_list;
}

/// `surfaces.cli.animated`, dotted: image extensions read as a video through ffmpeg (a GIF; stb's
/// GIF reader is compiled out), a stated widening of what the video path takes.
pub fn animatedExts() []const []const u8 {
    load();
    return animated_list;
}

/// The substring rewrites applied to a lowercased format token, in the asset's order.
pub fn normalizations() []const [2][]const u8 {
    load();
    return norm_list;
}

/// Whether `len` is a plausible filename-extension length — the `{n,m}` bounds in the
/// asset's `extensionPattern`, which is all a surface without a regex engine needs of it.
pub fn extLenOk(len: usize) bool {
    load();
    return len >= ext_min and len <= ext_max;
}

/// Does this path or URL take the video path by its extension (a video, or an animated image),
/// a query or fragment aside?
pub fn looksLikeVideo(path: []const u8) bool {
    return endsWithAny(path, videoExts()) or endsWithAny(path, animatedExts());
}

/// An animated image (`surfaces.cli.animated`) by its extension, a query or fragment aside.
pub fn looksAnimated(path: []const u8) bool {
    return endsWithAny(path, animatedExts());
}

fn endsWithAny(path: []const u8, exts: []const []const u8) bool {
    const p = path[0 .. std.mem.indexOfAny(u8, path, "?#") orelse path.len];
    for (exts) |ext| {
        if (p.len >= ext.len and std.ascii.eqlIgnoreCase(p[p.len - ext.len ..], ext)) return true;
    }
    return false;
}

/// Each extension of `rows` rewritten with its leading dot into `text`, sliced into `storage`.
fn dotted(rows: []const std.json.Value, storage: [][]const u8, text: []u8) []const []const u8 {
    if (rows.len == 0 or rows.len > storage.len) @panic("mediaTypes.json: bad cli extension count");
    var n: usize = 0;
    for (rows, 0..) |v, i| {
        const ext = v.string;
        text[n] = '.';
        @memcpy(text[n + 1 ..][0..ext.len], ext);
        storage[i] = text[n .. n + 1 + ext.len];
        n += 1 + ext.len;
    }
    return storage[0..rows.len];
}

/// The `image/` and `video/` media-type prefixes a `data:` URI is matched against.
pub fn imagePrefix() []const u8 {
    load();
    return image_prefix;
}
pub fn videoPrefix() []const u8 {
    load();
    return video_prefix;
}

/// The media type a `.stencil` file's embedded image is labelled with: an extension `projectImage`
/// lists takes its `mimeOverrides` entry, else `image/<ext>`; any other takes the `fallback`.
pub fn projectImageMime(ext: []const u8) []const u8 {
    load();
    for (project_list) |row| if (std.ascii.eqlIgnoreCase(row[0], ext)) return row[1];
    return project_fallback;
}

fn load() void {
    if (loaded) return;
    loaded = true;
    var fba = std.heap.FixedBufferAllocator.init(&json_scratch);
    const root = std.json.parseFromSliceLeaky(std.json.Value, fba.allocator(), media_types_json, .{}) catch
        @panic("embedded mediaTypes.json is malformed");
    const obj = root.object;

    const cli = obj.get("surfaces").?.object.get("cli").?.object;
    video_list = dotted(cli.get("video").?.array.items, &video_storage, &video_text);
    animated_list = dotted(cli.get("animated").?.array.items, &animated_storage, &animated_text);

    var it = obj.get("normalize").?.object.iterator(); // an ArrayHashMap — insertion order
    var k: usize = 0;
    while (it.next()) |kv| : (k += 1) {
        norm_storage[k] = .{ kv.key_ptr.*, kv.value_ptr.*.string };
    }
    norm_list = norm_storage[0..k];

    const pattern = obj.get("extensionPattern").?.string;
    const open = std.mem.indexOfScalar(u8, pattern, '{') orelse @panic("mediaTypes.json: extensionPattern has no {n,m}");
    const comma = std.mem.indexOfScalarPos(u8, pattern, open, ',').?;
    const close = std.mem.indexOfScalarPos(u8, pattern, comma, '}').?;
    ext_min = std.fmt.parseInt(usize, pattern[open + 1 .. comma], 10) catch @panic("mediaTypes.json: bad extensionPattern");
    ext_max = std.fmt.parseInt(usize, pattern[comma + 1 .. close], 10) catch @panic("mediaTypes.json: bad extensionPattern");

    image_prefix = obj.get("image").?.object.get("mimePrefix").?.string;
    video_prefix = obj.get("video").?.object.get("mimePrefix").?.string;

    const project = obj.get("projectImage").?.object;
    const exts = project.get("extensions").?.array.items;
    if (exts.len > project_storage.len) @panic("mediaTypes.json: too many projectImage extensions");
    const overrides = obj.get("mimeOverrides").?.object;
    var used: usize = 0;
    for (exts, 0..) |v, i| {
        const mime = if (overrides.get(v.string)) |o| o.string else blk: {
            const s = std.fmt.bufPrint(project_text[used..], "{s}{s}", .{ image_prefix, v.string }) catch
                @panic("mediaTypes.json: a projectImage extension is too long");
            used += s.len;
            break :blk s;
        };
        project_storage[i] = .{ v.string, mime };
    }
    project_list = project_storage[0..exts.len];
    project_fallback = project.get("fallback").?.string;
}
