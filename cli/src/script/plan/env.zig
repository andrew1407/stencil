//! What planning a block works in: the registry's caps, the picture's size, and the surface it
//! plans for with the refusal it may leave. sequence.zig re-exports all of it.
const std = @import("std");

/// A copy of the op-plan envelope's `limits.MAX_ACTIONS` (common/config/llm/opRegistry.json),
/// which this layer sits below; tests/script/script_plan_test.zig pins the two together.
pub const MAX_ACTIONS: usize = 16;
/// `limits.MAX_UNDO_STEPS` of the same registry, pinned the same way.
pub const MAX_STEPS: usize = 20;

/// The image size lengths resolve against; it moves as the block's crops narrow it.
pub const Dims = struct { w: f64, h: f64 };

/// Why a block cannot be planned: the op it stopped at, and the diagnostic the envelope reports.
pub const Refusal = struct { op: u32, code: []const u8, message: []const u8 };

/// What planning reads beyond the script. `remote`: the script's author is off this machine —
/// the bot, url-only by llm-contract §10 — so no local file is read, and a fetch refuses
/// loopback as well, as the bot's own guard does.
pub const Env = struct { io: std.Io, remote: bool = false, refusal: ?Refusal = null };
