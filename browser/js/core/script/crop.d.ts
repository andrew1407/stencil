// Shape of crop.js — the two `@crop` forms, keys and positional insets, and `@tilt`.
import type { ScriptDiagnostic, ScriptOp } from './types.js';
import type { ScriptStmt } from './parser.js';
import type { EvalState } from './lineStyle.js';
export const argsCrop: (
  st: ScriptStmt, state: EvalState, op: ScriptOp, diags: ScriptDiagnostic[],
) => boolean;
/** @tilt <degrees> [at (x,y)]: toks [x, y] (none = the centre), nums [degrees]. */
export const argsTilt: (
  st: ScriptStmt, state: EvalState, op: ScriptOp, diags: ScriptDiagnostic[],
) => boolean;
