// A formula compiled once to postfix steps and run per point — port of
// core/parse/formulaProgram.cpp. Recursive descent (never `eval` / `new Function`) over
// `+ - * / ** ( )`, a variable and the FormulaContext constants; a name resolves per run.
import { formulaConstant } from './formulaContext.js';
import { isAsciiSpace } from './ascii.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

// The recursion cap, equal to the core compiler's MAX_DEPTH so wasm and this fallback agree.
const MAX_DEPTH = 256;
const MAX_CHARS = constants.LIMITS.formulaMaxChars;

const NUM = 0, NAME = 1, NEG = 2, ADD = 3, SUB = 4, MUL = 5, DIV = 6, POW = 7;

const isDigit = (c) => c >= '0' && c <= '9';
const isNameStart = (c) => (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c === '_';
const isNamePart = (c) => isNameStart(c) || isDigit(c);

class Compiler {
  constructor(src) {
    this.src = src;
    this.pos = 0;
    this.ok = true;
    this.depth = 0;
    this.ops = [];
    this.args = [];
  }

  emit(op, arg = 0) {
    this.ops.push(op);
    this.args.push(arg);
  }

  skipSpaces() {
    while (this.pos < this.src.length && isAsciiSpace(this.src[this.pos])) this.pos += 1;
  }

  peek() {
    this.skipSpaces();
    return this.pos < this.src.length ? this.src[this.pos] : '\0';
  }

  match2(a, b) {
    this.skipSpaces();
    if (this.pos + 1 < this.src.length && this.src[this.pos] === a && this.src[this.pos + 1] === b) {
      this.pos += 2;
      return true;
    }
    return false;
  }

  match(a) {
    this.skipSpaces();
    if (this.pos < this.src.length && this.src[this.pos] === a) {
      this.pos += 1;
      return true;
    }
    return false;
  }

  parseExpr() {
    if (++this.depth > MAX_DEPTH) { this.ok = false; this.depth -= 1; return; }
    this.parseTerm();
    while (this.ok) {
      if (this.match('+')) { this.parseTerm(); this.emit(ADD); }
      else if (this.match('-')) { this.parseTerm(); this.emit(SUB); }
      else break;
    }
    this.depth -= 1;
  }

  parseTerm() {
// '**' is consumed inside parsePower, so the cursor never sits on '**' here.
    this.parseUnary();
    while (this.ok) {
      if (this.match('*')) { this.parseUnary(); this.emit(MUL); }
      else if (this.match('/')) { this.parseUnary(); this.emit(DIV); }
      else break;
    }
  }

  parseUnary() {
    if (++this.depth > MAX_DEPTH) { this.ok = false; this.depth -= 1; return; }
    this.skipSpaces();
    if (this.match('+')) this.parseUnary();
    else if (this.match('-')) { this.parseUnary(); this.emit(NEG); }
    else this.parsePower();
    this.depth -= 1;
  }

  parsePower() {
    this.parsePrimary();
    if (this.match2('*', '*')) {
      this.parseUnary();
      this.emit(POW);
    }
  }

  parsePrimary() {
    if (this.match('(')) {
      this.parseExpr();
      if (!this.match(')')) this.ok = false;
      return;
    }
    const c = this.peek();
    if (isDigit(c) || c === '.') this.parseNumber();
    else if (isNameStart(c)) this.parseIdentifier();
    else this.ok = false;
  }

  parseNumber() {
    this.skipSpaces();
    const s = this.src;
    const start = this.pos;
    while (this.pos < s.length && (isDigit(s[this.pos]) || s[this.pos] === '.')) this.pos += 1;
    if (this.pos < s.length && (s[this.pos] === 'e' || s[this.pos] === 'E')) {
      const save = this.pos;
      this.pos += 1;
      if (this.pos < s.length && (s[this.pos] === '+' || s[this.pos] === '-')) this.pos += 1;
      if (this.pos < s.length && isDigit(s[this.pos])) {
        while (this.pos < s.length && isDigit(s[this.pos])) this.pos += 1;
      } else {
        this.pos = save;
      }
    }
// The longest numeric prefix ("1.2.3" → 1.2), NaN only when nothing parsed; C++ reads it the
// same way through core::parseDecimalPrefix (core/parse/decimal.hpp), never std::stod.
    const value = parseFloat(s.slice(start, this.pos));
    if (!Number.isFinite(value)) { this.ok = false; return; }
    this.emit(NUM, value);
  }

// Longest run wins: `PAGE_WIDTHS` is one unknown name, not a constant plus junk.
  parseIdentifier() {
    this.skipSpaces();
    const start = this.pos;
    while (this.pos < this.src.length && isNamePart(this.src[this.pos])) this.pos += 1;
    this.emit(NAME, this.src.slice(start, this.pos));
  }
}

const runSteps = (ops, args, varName, varValue, ctx, stack) => {
  let n = 0;
  for (let i = 0; i < ops.length; i += 1) {
    const op = ops[i];
    if (op === NUM) { stack[n++] = args[i]; continue; }
    if (op === NAME) {
      const v = formulaConstant(ctx, args[i], varName, varValue);
      if (v === null) return null;
      stack[n++] = v;
      continue;
    }
    if (op === NEG) { stack[n - 1] = -stack[n - 1]; continue; }
    const b = stack[--n];
    const a = stack[n - 1];
    if (op === ADD) stack[n - 1] = a + b;
    else if (op === SUB) stack[n - 1] = a - b;
    else if (op === MUL) stack[n - 1] = a * b;
    else if (op === DIV) stack[n - 1] = a / b;
    else stack[n - 1] = Math.pow(a, b);
  }
  return n === 1 && Number.isFinite(stack[0]) ? stack[0] : null;
};

// → { run(varName, varValue, ctx) → a finite number or null }, or null when the text does not
// parse or is past LIMITS.formulaMaxChars.
export const compileFormula = (expr) => {
  const src = String(expr ?? '');
  if (src.length > MAX_CHARS) return null;
  const c = new Compiler(src);
  c.parseExpr();
  c.skipSpaces();
  if (!c.ok || c.pos !== src.length) return null;
  const { ops, args } = c;
  const stack = [];
  return { run: (varName, varValue, ctx) => runSteps(ops, args, varName, varValue, ctx, stack) };
};
