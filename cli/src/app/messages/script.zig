//! What `/script` and `/script-run` say, one named constant each, as messages.zig keeps the
//! rest of the console's strings.

pub const usage = "usage: /script <directives…>  (';' separates statements, e.g. /script @crop 25%;@filter bw)\n";
pub const run_needs_path = "usage: /script-run <file.stc>\n";
pub const unreadable = "could not read that script\n";
pub const failed = "the script stopped partway — nothing was applied\n";
pub const op_unresolved = "the script stopped at op {d} (@{s}): its lengths resolve to nothing on this image, or its layout cannot be read — nothing was applied\n";
pub const no_edits = "that script recorded no edit here\n";
pub const source_ignored = "/script ignores @source — the ops apply to the loaded image\n";
pub const save_ignored = "/script ignores @save — use '/save <path>' to write the result\n";
pub const frame_ignored = "/script ignores @frame — the console edits the loaded image\n";
pub const no_such_line = "the script stopped at op {d}: there is no line {d} — nothing was applied\n";
