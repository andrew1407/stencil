//! Typed Zig bridge over the core's .stc script ABI (../core/abi/cliScriptApi.h). `parse` hands the
//! text through as ptr+len, so a script never needs core.zig's 4 KiB scratch. Every string
//! handed back points into the handle and dies with it — copy before destroy.
const std = @import("std");

const c = @import("../core/cApi.zig");

pub const TokenKind = enum(c_int) {
    comment = 0,
    directive = 1,
    keyword = 2,
    number = 3,
    unit = 4,
    color = 5,
    string = 6,
    param = 7,
    punct = 8,
    ident = 9,
    err = 10,
};

pub const OpKind = enum(c_int) {
    open = 0,
    frame = 1,
    crop = 2,
    filter = 3,
    line = 4,
    rect = 5,
    layout = 6,
    save = 7,
    undo = 8,
    redo = 9,
    fit = 10,
    tilt = 11,
    rotateLine = 12,
};

pub const SourceKind = enum(c_int) { project = 0, file = 1, url = 2, dir = 3, glob = 4 };

pub const Severity = enum(c_int) { err = 0, warning = 1 };

pub const Span = struct { line: u32, col: u32, len: u32 }; // 1-based; col and len in bytes
pub const Diagnostic = struct {
    severity: Severity,
    code: []const u8,
    line: u32,
    col: u32,
    len: u32,
    message: []const u8,
    /// The `@use stencil` call a template-body diagnostic came from.
    related: ?Span = null,
};

pub const Token = struct { kind: TokenKind, line: u32, col: u32, len: u32 };

pub const Block = struct {
    source: []const u8,
    kind: SourceKind,
    frame: u32,
    op_start: u32,
    op_count: u32,
};

pub const Op = struct {
    kind: OpKind,
    block: u32,
    edit_index: u32,
    line: u32,
    col: u32,
    str_count: u32,
    num_count: u32,
};

pub const Error = error{ ParseFailed, ResolveFailed };

/// CSS pixels per cm at 96 dpi — the basis every surface resolves a script length against, so
/// a planned crop and a run crop land on the same pixels.
pub const PX_PER_CM: f64 = 96.0 / 2.54;

/// The widest `resolve` result: MAX_POINTS_PER_LINE points plus thickness and pointSize.
pub const MAX_RESOLVE: usize = 2 * (200 + 1);
pub const ResolveBuf = [MAX_RESOLVE]f64;

/// A parsed script. `deinit` frees the core handle; every slice this returns dies with it.
pub const Script = struct {
    handle: c_int,

    pub fn parse(text: []const u8) Error!Script {
        const h = c.stencil_cli_scriptParse(text.ptr, @intCast(text.len));
        if (h == 0) return Error.ParseFailed;
        return .{ .handle = h };
    }

    pub fn deinit(self: *Script) void {
        c.stencil_cli_scriptDestroy(self.handle);
        self.handle = 0;
    }

    pub fn errorCount(self: Script) u32 {
        const n = c.stencil_cli_scriptErrorCount(self.handle);
        return if (n < 0) 0 else @intCast(n);
    }

    pub fn hasErrors(self: Script) bool {
        return self.errorCount() > 0;
    }

    pub fn diagnosticCount(self: Script) u32 {
        const n = c.stencil_cli_scriptDiagCount(self.handle);
        return if (n < 0) 0 else @intCast(n);
    }

    pub fn diagnostic(self: Script, i: u32) ?Diagnostic {
        var sev: c_int = 0;
        var line: c_int = 0;
        var col: c_int = 0;
        var len: c_int = 0;
        var code: [*c]const u8 = null;
        const msg = c.stencil_cli_scriptDiagAt(self.handle, @intCast(i), &sev, &line, &col, &len, &code);
        if (msg == null or code == null) return null;
        var at: [3]c_int = .{ 0, 0, 0 };
        const related = c.stencil_cli_scriptDiagRelated(self.handle, @intCast(i), &at[0], &at[1], &at[2]) == 1;
        return .{
            .severity = @fromBackingInt(@intCast(sev)),
            .code = std.mem.span(code),
            .line = @intCast(line),
            .col = @intCast(col),
            .len = @intCast(len),
            .message = std.mem.span(msg),
            .related = if (related) .{ .line = @intCast(at[0]), .col = @intCast(at[1]), .len = @intCast(at[2]) } else null,
        };
    }

    pub fn tokenCount(self: Script) u32 {
        const n = c.stencil_cli_scriptTokenCount(self.handle);
        return if (n < 0) 0 else @intCast(n);
    }

    pub fn token(self: Script, i: u32) ?Token {
        var kind: c_int = 0;
        var line: c_int = 0;
        var col: c_int = 0;
        var len: c_int = 0;
        if (c.stencil_cli_scriptTokenAt(self.handle, @intCast(i), &kind, &line, &col, &len) == 0) return null;
        return .{ .kind = @fromBackingInt(@intCast(kind)), .line = @intCast(line), .col = @intCast(col), .len = @intCast(len) };
    }

    pub fn blockCount(self: Script) u32 {
        const n = c.stencil_cli_scriptBlockCount(self.handle);
        return if (n < 0) 0 else @intCast(n);
    }

    pub fn block(self: Script, i: u32) ?Block {
        var kind: c_int = 0;
        var frame: c_int = 0;
        var start: c_int = 0;
        var count: c_int = 0;
        const spec = c.stencil_cli_scriptBlockAt(self.handle, @intCast(i), &kind, &frame, &start, &count);
        if (spec == null) return null;
        return .{
            .source = std.mem.span(spec),
            .kind = @fromBackingInt(@intCast(kind)),
            .frame = @intCast(frame),
            .op_start = @intCast(start),
            .op_count = @intCast(count),
        };
    }

    pub fn opCount(self: Script) u32 {
        const n = c.stencil_cli_scriptOpCount(self.handle);
        return if (n < 0) 0 else @intCast(n);
    }

    pub fn op(self: Script, i: u32) ?Op {
        var kind: c_int = 0;
        var blk: c_int = 0;
        var edit: c_int = 0;
        var line: c_int = 0;
        var col: c_int = 0;
        var strs: c_int = 0;
        var nums: c_int = 0;
        if (c.stencil_cli_scriptOpAt(self.handle, @intCast(i), &kind, &blk, &edit, &line, &col, &strs, &nums) == 0)
            return null;
        return .{
            .kind = @fromBackingInt(@intCast(kind)),
            .block = @intCast(blk),
            .edit_index = @intCast(edit),
            .line = @intCast(line),
            .col = @intCast(col),
            .str_count = @intCast(strs),
            .num_count = @intCast(nums),
        };
    }

    /// NUL-terminated, so it reaches the core's C ABI (a LineDraw colour) without a copy.
    pub fn opStr(self: Script, i: u32, k: u32) [:0]const u8 {
        const s = c.stencil_cli_scriptOpStr(self.handle, @intCast(i), @intCast(k));
        return if (s == null) "" else std.mem.span(s);
    }

    pub fn opTokCount(self: Script, i: u32) u32 {
        const n = c.stencil_cli_scriptOpTokCount(self.handle, @intCast(i));
        return if (n < 0) 0 else @intCast(n);
    }

    /// One UNRESOLVED length token ("10%", "-1in"); `resolve` turns them into pixels.
    pub fn opTok(self: Script, i: u32, k: u32) []const u8 {
        const s = c.stencil_cli_scriptOpTok(self.handle, @intCast(i), @intCast(k));
        return if (s == null) "" else std.mem.span(s);
    }

    pub fn opNum(self: Script, i: u32, k: u32) ?f64 {
        var v: f64 = 0;
        if (c.stencil_cli_scriptOpNum(self.handle, @intCast(i), @intCast(k), &v) == 0) return null;
        return v;
    }

    /// Length tokens -> pixels against the size the caller holds right now. `out` must be
    /// big enough for the op's layout (see cliApi.h); returns the slice actually written.
    pub fn resolve(self: Script, i: u32, w: f64, h: f64, px_per_cm_x: f64, px_per_cm_y: f64, out: []f64) Error![]f64 {
        const n = c.stencil_cli_scriptOpResolve(self.handle, @intCast(i), w, h, px_per_cm_x, px_per_cm_y, out.ptr, @intCast(out.len));
        if (n < 0) return Error.ResolveFailed;
        return out[0..@intCast(n)];
    }

    pub fn dump(self: Script) []const u8 {
        const s = c.stencil_cli_scriptDump(self.handle);
        return if (s == null) "" else std.mem.span(s);
    }
};
