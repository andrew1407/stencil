// Shape of crop.js — the two `@crop` forms, keys and positional insets, `@tilt` and `@rotate-line`.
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
/** @rotate-line <n> <degrees> [at (x,y)]: toks [x, y] (none = the line's centre), nums [n, degrees]; n from 1, or -1 the last. */
export const argsRotateLine: (
  st: ScriptStmt, state: EvalState, op: ScriptOp, diags: ScriptDiagnostic[],
) => boolean;
