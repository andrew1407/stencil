//! The working image and its undo/redo stack: loading a picture, pushing one edit state,
//! stepping back and forth, and dropping everything.
const Session = @import("../session.zig").Session;
const image = @import("../../media/image.zig");
const EditState = @import("../session.zig").EditState;
const max_states = @import("../session.zig").max_states;
const state_mod = @import("state.zig");
const core = @import("../../core.zig");
const freeImg = @import("../session.zig").freeImg;
const rasterizeLinesJson = @import("../session.zig").rasterizeLinesJson;

pub fn hasImage(self: *Session) bool {
    return self.original != null;
}

/// The current derived view (valid whenever an image is loaded).
pub fn current(self: *Session) *image.Rgba8 {
    return &self.working.?;
}

/// Number of history states (for the "[n/m]" position indicator).
pub fn stateCount(self: *Session) usize {
    return self.history.items.len;
}

/// The current editing snapshot.
pub fn state(self: *Session) EditState {
    return self.history.items[self.cursor];
}

/// Push `next` as the new current state (dropping any redo states), then rebuild the view. Takes
/// ownership of `next` only on a successful append; a rebuild failure leaves the old view standing.
/// Past max_states, then while the points kept pass core's cap, the oldest edits drop off the front.
pub fn pushState(self: *Session, pushed: EditState) !void {
    var next = pushed;
    next.points = state_mod.pointsIn(self.gpa, next.lines());
    self.dropAfterCursor();
    if (self.run_floor) |floor| if (self.cursor > floor) {
        self.history.items[self.cursor].deinit(self.gpa);
        self.history.items[self.cursor] = next;
        self.rebuild() catch {};
        return;
    };
    try self.history.append(self.gpa, next); // append fails BEFORE ownership → caller frees
    self.cursor = self.history.items.len - 1;
    var drop = state_mod.evictions(self.history.items, max_states, core.historyCaps().points);
    while (drop > 0) : (drop -= 1) {
        self.history.items[1].deinit(self.gpa);
        _ = self.history.orderedRemove(1);
        self.cursor -= 1;
        if (self.run_floor) |*floor| floor.* -|= 1; // index 1 sits at or below a run's floor
    }
    self.rebuild() catch {};
}

pub fn undo(self: *Session) bool {
    if (self.cursor == 0) return false;
    self.cursor -= 1;
    self.rebuild() catch {};
    return true;
}

pub fn redo(self: *Session) bool {
    if (self.cursor + 1 >= self.history.items.len) return false;
    self.cursor += 1;
    self.rebuild() catch {};
    return true;
}

/// Revert to the pristine state, dropping every edit and the redo history.
pub fn revert(self: *Session) void {
    self.cursor = 0;
    self.dropAfterCursor();
    self.rebuild() catch {};
}

pub fn dropAfterCursor(self: *Session) void {
    var i = self.history.items.len;
    while (i > self.cursor + 1) : (i -= 1) self.history.items[i - 1].deinit(self.gpa);
    self.history.shrinkRetainingCapacity(self.cursor + 1);
}

pub fn clearAll(self: *Session) void {
    for (self.history.items) |*st| st.deinit(self.gpa);
    self.history.clearRetainingCapacity();
    if (self.original) |*o| o.deinit(self.gpa);
    self.original = null;
    if (self.source_bytes) |b| self.gpa.free(b);
    self.source_bytes = null;
    if (self.working) |*w| w.deinit(self.gpa);
    self.working = null;
    self.base.deinit(self.gpa);
    if (self.prompt_b64) |b| self.gpa.free(b);
    self.prompt_b64 = null;
    self.prompt_digest = 0;
    self.cursor = 0;
    if (self.label) |l| self.gpa.free(l);
    self.label = null;
    if (self.project_path) |p| self.gpa.free(p);
    self.project_path = null;
    self.temp = false;
    self.default_fmt = .png;
    self.filter_dirty = false;
    self.clearFormat();
}

/// Replace the whole session with a freshly loaded source: a pristine state over `img` as the new
/// original. `source_bytes` (ownership transferred) let a .stencil bundle embed the untouched original.
pub fn loadImage(self: *Session, img: image.Rgba8, label: []const u8, temp: bool, fmt: image.Format, source_bytes: ?[]u8) !void {
    const dup = self.gpa.dupe(u8, label) catch |e| {
        if (source_bytes) |b| self.gpa.free(b);
        return freeImg(self.gpa, img, e);
    };
    self.clearAll();
    self.history.append(self.gpa, .{}) catch |e| {
        self.gpa.free(dup);
        if (source_bytes) |b| self.gpa.free(b);
        return freeImg(self.gpa, img, e);
    };
    self.original = img;
    self.original_gen +%= 1;
    self.source_bytes = source_bytes;
    self.label = dup;
    self.temp = temp;
    self.default_fmt = fmt;
    self.cursor = 0;
    try self.rebuild();
}

/// Rebuild the derived view from the original + the current snapshot:
/// mirror → rotate → crop → tilt → filter → rasterize lines. Replaces `working`.
pub fn rebuild(self: *Session) !void {
    if (self.original == null) return;
    var img = try self.viewWithoutLines();
    errdefer img.deinit(self.gpa);
    rasterizeLinesJson(self.gpa, &img, self.history.items[self.cursor].lines());
    if (self.working) |*w| w.deinit(self.gpa);
    self.working = img;
}

/// The current view derived WITHOUT the drawn lines (mirror → rotate → crop → tilt → filter only) — what `rebuild`
/// rasterizes onto, and what a variant render starts from. Served from `base` (derivedView.zig).
pub fn viewWithoutLines(self: *Session) !image.Rgba8 {
    const st = self.history.items[self.cursor];
    return self.base.view(self.gpa, self.original.?, .{
        .rotation = st.rotation,
        .mirrored = st.mirrored,
        .crop = st.crop,
        .turn = st.turn,
        .mode = st.filter_mode,
        .color = st.filter_color,
    });
}
