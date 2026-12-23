// Shape of script.js — the .stc entry point: parse, dump, and resolve geometry.
import type { ScriptBlock, ScriptDiagnostic, ScriptOp, ScriptToken } from './script/types.js';
export interface ScriptProgram {
  tokens: ScriptToken[];
  diagnostics: ScriptDiagnostic[];
  blocks: ScriptBlock[];
  ops: ScriptOp[];
  readonly errorCount: number;
  readonly hasErrors: boolean;
}
export interface ResolvedShape {
  points: { x: number; y: number }[];
  thickness: number;
  pointSize: number;
}
export interface CropSpec {
  x1?: string; x2?: string; y1?: string; y2?: string; aspect?: string; landscape?: boolean;
}
export const parseScript: (text: string) => ScriptProgram;
export const scriptDump: (program: ScriptProgram) => string;
export const scriptDiagnostics: (program: ScriptProgram) => string;
export const resolveShape: (
  op: ScriptOp, size: { width: number; height: number; pxPerCm?: number; pxPerCmX?: number; pxPerCmY?: number },
) => ResolvedShape | null;
/** A tilt's degrees and pivot px against the current size; the centre without an 'at'. */
export const resolveTilt: (
  op: ScriptOp, size: { width: number; height: number; pxPerCm?: number; pxPerCmX?: number; pxPerCmY?: number },
) => { degrees: number; x: number; y: number } | null;
/** A line turn's 1-based line (-1 the last), degrees and pivot px; `at` null is the line's own centre. */
export const resolveRotateLine: (
  op: ScriptOp, size: { width: number; height: number; pxPerCm?: number; pxPerCmX?: number; pxPerCmY?: number },
) => { line: number; degrees: number; at: { x: number; y: number } | null } | null;
export const cropSpecOf: (op: ScriptOp) => CropSpec;
