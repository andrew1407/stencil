// Shape of formulaProgram.js — a formula compiled once to postfix steps, run per point.
import type { FormulaContext } from './formulaContext.js';

export interface FormulaProgram {
  /** The finite result with `varName` bound to `varValue`, or null. */
  run: (varName: string, varValue: number, ctx: FormulaContext | null) => number | null;
}

/** null when the text does not parse or is past LIMITS.formulaMaxChars. */
export declare const compileFormula: (expr: unknown) => FormulaProgram | null;
