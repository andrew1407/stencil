import { core } from '../abi/stencilCore.js';
import { withProbeAxes } from './formulaContext.js';
import { compileFormula } from './formulaProgram.js';
import { isAsciiBlank as isBlankFormula } from './ascii.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

// Port of core/parse/formulaParser.cpp over formulaProgram.js, so server-supplied formulas stay
// inert: a syntax error is invalid (→ identity).

// Longest expression parsed (core MAX_CHARS); counted in UTF-16 units here and bytes there, which
// agree on every formula that can parse, since any non-ASCII character is invalid on both sides.
export const FORMULA_MAX_CHARS = constants.LIMITS.formulaMaxChars;

// A stored or peer formula as the editor keeps it: a string within the cap, else none (it could
// never apply on any surface).
export const formulaText = (v) => (typeof v === 'string' && v.length <= FORMULA_MAX_CHARS ? v : '');

// A finite number or null.
const evaluate = (expr, varName, value, ctx) => compileFormula(expr)?.run(varName, value, ctx) ?? null;

export class FormulaEngine {
// Empty = valid (identity).
  validate = core.bind('formulaValidate', (expr, varName) => {
    if (isBlankFormula(expr)) return true;
    return evaluate(expr, varName, 1, null) !== null;
  });

// Returns the original when formulas are off, the expression is empty, or evaluation fails;
// the first two never cross into wasm.
  #apply = core.bind('formulaApply', (expr, varName, val) => {
    const result = evaluate(expr, varName, val, null);
    return result !== null ? result : val;
  });
  apply = (expr, varName, val, allowFormulas) =>
    (!allowFormulas || isBlankFormula(expr) ? val : this.#apply(expr, varName, val, true));

// The same two with the named constants in reach; an axis `ctx` leaves unset validates at 1.
  validateCtx = core.bind('formulaValidateCtx', (expr, ctx) => {
    if (isBlankFormula(expr)) return true;
    return evaluate(expr, '\0', 0, withProbeAxes(ctx)) !== null;
  });

// `val` still binds `varName` and is the fallback; `ctx` carries the other axis.
  #applyCtx = core.bind('formulaApplyCtx', (expr, varName, val, allowFormulas, ctx) => {
    const result = evaluate(expr, varName, val, ctx);
    return result !== null ? result : val;
  });
  applyCtx = (expr, varName, val, allowFormulas, ctx) =>
    (!allowFormulas || isBlankFormula(expr) ? val : this.#applyCtx(expr, varName, val, true, ctx));
}
