// Port of core/script/args.cpp — the per-directive argument grammars, minus crop
// (crop.js) and `@use` (lineStyle.js).
import { makeDiag, tokenOfStmt } from './diagnostics.js';
import { SOURCE_KINDS, asciiLower, classifySource } from './types.js';
import { cursorOf, isColorToken, joinWords, parseIntClamped, readPointList } from './values.js';

// Where a whole-statement complaint points: the first argument, or the directive itself.
export const whereOf = (st, fallbackText) =>
  st.args.length > 0 ? st.args[0] : { ...tokenOfStmt(st), text: fallbackText };

export const argsFilter = (st, op, diags) => {
  const word = joinWords(st.args);
  const where = whereOf(st, '@filter');
  if (!word) {
    diags.push(makeDiag('error', 'E_ARG_COUNT', where,
      '@filter needs a mode (bw, sepia, invert, contour, none) or a colour'));
    return false;
  }
  const low = asciiLower(word);
  if (low === 'bw' || low === 'sepia' || low === 'invert' || low === 'contour' || low === 'none') {
    op.strs = [low, ''];
    return true;
  }
  if (st.args.length === 1 && isColorToken(st.args[0])) {
    op.strs = ['custom', word];
    return true;
  }
  diags.push(makeDiag('error', 'E_UNKNOWN_FILTER', where, `'${word}' is not a filter mode or a colour`));
  return false;
};

export const argsShape = (st, state, locked, op, diags) => {
  const c = cursorOf(st.args);
  const where = whereOf(st, '@line');
  const pts = readPointList(c, state.unit, diags);
  if (!pts) return false;
  if (pts.length / 2 < 2) {
    diags.push(makeDiag('error', 'E_LINE_NEEDS_POINTS', where,
      `${locked ? '@rect' : '@line'} needs at least two points`));
    return false;
  }
  op.strs = [state.style.color, state.style.style, state.style.fillColor, state.style.pointColor];
  op.toks = pts;
  op.nums = [state.style.thickness, state.style.pointSize, locked ? 1 : 0];
  return true;
};

export const argsLayout = (st, op, diags) => {
  const words = [];
  let mode = 'combine';
  for (const t of st.args) {
    if (t.kind === 'punct') continue;
    const low = asciiLower(t.text);
    if (low === 'combine' || low === 'replace') { mode = low; continue; }
    words.push(t);
  }
  const src = joinWords(words);
  const where = whereOf(st, '@layout');
  if (!src) {
    diags.push(makeDiag('error', 'E_ARG_COUNT', where, '@layout needs a path or URL'));
    return false;
  }
  op.strs = [src, mode];
  op.nums = [SOURCE_KINDS.indexOf(classifySource(src))];
  return true;
};

// constants.json PAGE_FIT, in its order (tests/core/script pins both lists to it).
const FIT_WORDS = ['crop', 'fitPortrait', 'fitLandscape', 'placePortrait', 'placeLandscape'];
const ANCHOR_WORDS = ['center', 'bottomLeft', 'bottomRight', 'topLeft', 'topRight',
  'bottomCenter', 'topCenter', 'leftCenter', 'rightCenter'];
const canonicalWord = (words, w) => words.find((c) => asciiLower(c) === asciiLower(w)) ?? '';

export const argsFit = (st, op, diags) => {
  const words = st.args.filter((t) => t.kind !== 'punct');
  if (words.length === 0) {
    diags.push(makeDiag('error', 'E_ARG_COUNT', whereOf(st, '@fit'),
      '@fit needs a mode (crop, fitPortrait, fitLandscape, placePortrait, placeLandscape)'));
    return false;
  }
  if (words.length > 2) {
    diags.push(makeDiag('error', 'E_BAD_TOKEN', words[2], '@fit takes a mode and an optional anchor'));
    return false;
  }
  const fit = canonicalWord(FIT_WORDS, words[0].text);
  if (!fit) {
    diags.push(makeDiag('error', 'E_UNKNOWN_FIT', words[0], `'${words[0].text}' is not a page fit`));
    return false;
  }
  const anchor = words.length === 2 ? canonicalWord(ANCHOR_WORDS, words[1].text) : '';
  if (words.length === 2 && !anchor) {
    diags.push(makeDiag('error', 'E_UNKNOWN_FIT', words[1], `'${words[1].text}' is not a page anchor`));
    return false;
  }
  op.strs = [fit, anchor];
  return true;
};

export const argsSave = (st, op) => {
  op.strs = [joinWords(st.args)];
  return true;
};

export const argsFrame = (st, op, diags) => {
  const where = whereOf(st, '@frame');
  if (st.args.length === 0 || st.args[0].kind !== 'number') {
    diags.push(makeDiag('error', 'E_ARG_COUNT', where, '@frame needs a frame index'));
    return false;
  }
  const n = parseIntClamped(st.args[0].text);
  if (n < 0) {
    diags.push(makeDiag('error', 'E_BAD_TOKEN', st.args[0], 'a frame index cannot be negative'));
    return false;
  }
  op.nums = [n];
  return true;
};
