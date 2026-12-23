// Port of core/script/crop.cpp — the two `@crop` forms, keys and positional insets, `@tilt` and `@rotate-line`.
import { whereOf } from './args.js';
import { makeDiag } from './diagnostics.js';
import { asciiLower, unquoteWord } from './types.js';
import {
  cursorOf, isMalformedNumber, isPunct, malformedNumberMessage, numberValue, readLength, readPointList,
  skipPunct,
} from './values.js';

const CROP_KEYS = Object.freeze(['x1', 'x2', 'y1', 'y2', 'aspect']);

// '-10%' flips to the far edge; an inset is the same distance from either side.
const mirror = (tok) => (tok.startsWith('-') ? tok.slice(1) : `-${tok}`);

// The CROP_ASPECT form resolveCropRect applies: two whole numbers above zero, 'W:H'.
const isAspectRatio = (s) => /^0*[1-9][0-9]*:0*[1-9][0-9]*$/.test(s);

export const argsCrop = (st, state, op, diags) => {
  const c = cursorOf(st.args);
  const where = whereOf(st, '@crop');
  const edges = ['', '', '', '']; // x1, x2, y1, y2
  let aspect = '';
  let sawKey = false;
  let sawPositional = false;
  const positional = [];
  let landscape = 0;

  while (c.i < c.args.length) {
    skipPunct(c, ',');
    if (c.i >= c.args.length) break;
    const t = c.args[c.i];
    const slot = t.kind === 'ident' ? CROP_KEYS.indexOf(asciiLower(t.text)) : -1;

    if (slot >= 0) {
      sawKey = true;
      c.i += 1;
      skipPunct(c, '=');
      if (slot === 4) { // aspect takes a raw 'W:H' word, not a length
        if (c.i >= c.args.length) {
          diags.push(makeDiag('error', 'E_BAD_TOKEN', t, "'aspect' needs a W:H ratio"));
          return false;
        }
        const value = c.args[c.i];
        aspect = unquoteWord(value.text);
        c.i += 1;
        // The lexer splits '3:2' on the ':'; re-join the far side.
        if (c.i < c.args.length && isPunct(c.args[c.i], ':')) {
          c.i += 1;
          if (c.i < c.args.length) { aspect += `:${c.args[c.i].text}`; c.i += 1; }
        }
        if (!isAspectRatio(aspect)) {
          diags.push(makeDiag('error', 'E_BAD_TOKEN', value,
            "'aspect' needs a W:H ratio of two whole numbers above 0"));
          return false;
        }
        continue;
      }
      const tok = readLength(c, state.unit);
      if (tok === null) {
        diags.push(makeDiag('error', 'E_BAD_TOKEN', c.args[c.i] ?? t,
          `'${asciiLower(t.text)}' needs a length`));
        return false;
      }
      edges[slot] = tok;
      continue;
    }
    if (t.kind === 'number') {
      sawPositional = true;
      positional.push(readLength(c, state.unit));
      continue;
    }
    if (t.kind === 'ident' && asciiLower(t.text) === 'landscape') {
      landscape = 1;
      c.i += 1;
      continue;
    }
    if (isMalformedNumber(t)) {
      diags.push(makeDiag('error', 'E_BAD_TOKEN', t, malformedNumberMessage(t)));
      return false;
    }
    diags.push(makeDiag('error', 'E_CROP_UNKNOWN_KEY', t,
      `'${t.text}' is not a crop key (x1, x2, y1, y2, aspect)`));
    return false;
  }

  if (sawKey && sawPositional) {
    diags.push(makeDiag('error', 'E_CROP_MIXED_FORM', where,
      '@crop takes either key=value pairs or bare insets, not both'));
    return false;
  }
  if (sawPositional) {
    if (positional.length === 1) {
      edges[0] = positional[0];
      edges[1] = mirror(positional[0]);
      edges[2] = positional[0];
      edges[3] = mirror(positional[0]);
    } else if (positional.length === 2) {
      edges[0] = positional[0];
      edges[1] = mirror(positional[0]);
      edges[2] = positional[1];
      edges[3] = mirror(positional[1]);
    } else if (positional.length === 4) {
      edges[0] = positional[0];
      edges[2] = positional[1];
      edges[1] = positional[2];
      edges[3] = positional[3];
    } else {
      diags.push(makeDiag('error', 'E_CROP_ARITY', where,
        `@crop takes 1, 2 or 4 insets, got ${positional.length}`));
      return false;
    }
  }
  if (!sawKey && !sawPositional) {
    diags.push(makeDiag('error', 'E_ARG_COUNT', where, '@crop needs an argument'));
    return false;
  }

  op.strs = [aspect];
  op.toks = edges;
  op.nums = [landscape];
  return true;
};

// What the two turns say when their arguments do not read.
const TILT_WORDS = Object.freeze({
  word: '@tilt',
  usage: "@tilt needs degrees, e.g. '@tilt 7.5' or '@tilt -30 at (120, 80)'",
  range: 'a tilt is at most 360 degrees either way',
  shape: "@tilt takes degrees and an optional 'at (x, y)'",
});
const ROTATE_LINE_WORDS = Object.freeze({
  word: '@rotate-line',
  usage: "@rotate-line needs a line and degrees, e.g. '@rotate-line 1 30' or '@rotate-line -1 90 at (120, 80)'",
  range: 'a line turns at most 360 degrees either way',
  shape: "@rotate-line takes a line, degrees and an optional 'at (x, y)'",
});
const MAX_LINE_NUMBER = 1_000_000; // so every host may hold it in an int

// The `<degrees> [at (x,y)]` tail @tilt and @rotate-line share -> toks [x, y], nums + degrees.
const readTurn = (st, c, state, say, op, diags) => {
  const t = c.args[c.i];
  if (t?.kind !== 'number') {
    diags.push(makeDiag('error', 'E_ARG_COUNT', whereOf(st, say.word), say.usage));
    return false;
  }
  const degrees = numberValue(t.text);
  if (!(degrees >= -360 && degrees <= 360)) {
    diags.push(makeDiag('error', 'E_BAD_TOKEN', t, say.range));
    return false;
  }
  c.i += 1;
  let pivot = [];
  if (c.i < c.args.length) {
    const at = c.args[c.i];
    if (at.kind !== 'ident' || asciiLower(at.text) !== 'at') {
      diags.push(makeDiag('error', 'E_BAD_TOKEN', at, say.shape));
      return false;
    }
    c.i += 1;
    pivot = readPointList(c, state.unit, diags);
    if (!pivot) return false;
    if (pivot.length !== 2) {
      diags.push(makeDiag('error', 'E_BAD_TOKEN', at, "'at' takes exactly one point (x, y)"));
      return false;
    }
  }
  op.toks = pivot;
  op.nums = [...op.nums, degrees];
  return true;
};

// @tilt <degrees> [at (x,y)] -> toks [x, y] (none = the centre), nums [degrees].
export const argsTilt = (st, state, op, diags) =>
  readTurn(st, cursorOf(st.args), state, TILT_WORDS, op, diags);

// @rotate-line <n> <degrees> [at (x,y)] -> toks [x, y] (none = the line's centre), nums [n, degrees];
// n counts the drawn lines from 1, or back from -1, the last.
export const argsRotateLine = (st, state, op, diags) => {
  const [t] = st.args;
  if (t?.kind !== 'number') {
    diags.push(makeDiag('error', 'E_ARG_COUNT', whereOf(st, ROTATE_LINE_WORDS.word), ROTATE_LINE_WORDS.usage));
    return false;
  }
  const n = numberValue(t.text);
  if (!Number.isInteger(n) || n === 0 || Math.abs(n) > MAX_LINE_NUMBER) {
    diags.push(makeDiag('error', 'E_BAD_TOKEN', t, 'a line is a whole number: 1 is the first, -1 the last'));
    return false;
  }
  op.nums = [n];
  const c = cursorOf(st.args);
  c.i = 1;
  return readTurn(st, c, state, ROTATE_LINE_WORDS, op, diags);
};
