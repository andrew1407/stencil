// The import-direction lint's machinery (tests/layerBoundary.test.js): the walk over browser/js, the
// source with comments (and string bodies) stripped, and the frozen-allowance ratchet.
import assert from 'node:assert';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const JS = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', '..', 'js');

export const walk = (rel, out = []) => {
  for (const e of fs.readdirSync(path.join(JS, rel), { withFileTypes: true })) {
    const child = rel ? `${rel}/${e.name}` : e.name;
    if (e.isDirectory()) { if (e.name !== 'wasm') walk(child, out); }
    else if (e.name.endsWith('.js')) out.push(child);
  }
  return out.sort();
};

// Code only: comments and, unless `keepStrings`, string/template bodies go, so a URL or a "window" in prose
// never counts (rule 2 keeps import specifiers). A template's `${…}` is code again; `holes`: its brace depth.
export const stripSource = (src, keepStrings = false) => {
  let out = '', quote = '', block = false, line = false;
  const holes = [];
  for (let i = 0; i < src.length; i++) {
    const c = src[i], n = src[i + 1];
    if (line) { if (c === '\n') { line = false; out += c; } continue; }
    if (block) { if (c === '*' && n === '/') { block = false; i++; } continue; }
    if (quote) {
      if (c === '\\') { if (keepStrings) out += c + n; i++; }
      else if (c === quote) { quote = ''; out += c; }
      else if (quote === '`' && c === '$' && n === '{') { holes.push(0); quote = ''; out += '${'; i++; }
      else if (c === '\n' || keepStrings) out += c;
      continue;
    }
    if (c === '/' && n === '/') { line = true; continue; }
    if (c === '/' && n === '*') { block = true; i++; continue; }
    if (c === '/' && REGEX_MAY_START.test(out)) { i = regexEnd(src, i); continue; }
    if (holes.length && c === '{') holes[holes.length - 1]++;
    if (holes.length && c === '}' && holes[holes.length - 1]-- === 0) { holes.pop(); quote = '`'; }
    else if (c === '"' || c === "'" || c === '`') quote = c;
    out += c;
  }
  return out;
};

export const stripped = (rel, keepStrings = false) => stripSource(fs.readFileSync(path.join(JS, rel), 'utf8'), keepStrings);

// A `/` after an operator, an opener or `return` opens a regex literal, not a division;
// its body (which may hold a quote, e.g. /"/g) is skipped up to the closing `/`.
const REGEX_MAY_START = /(?:[(,=:[!&|?{};+\-*%<>~^]|\b(?:return|typeof|case|in|of))\s*$/;
const regexEnd = (src, i) => {
  let cls = false;
  for (i++; i < src.length && src[i] !== '\n'; i++) {
    if (src[i] === '\\') i++;
    else if (cls) cls = src[i] !== ']';
    else if (src[i] === '[') cls = true;
    else if (src[i] === '/') break;
  }
  return i;
};

const count = (text, re) => (text.match(re) || []).length;

// Enforce a frozen allowance: every measured site must be listed with a count no lower
// than today's. A shrunk count is reported so the entry can be lowered in the same commit.
export const ratchet = (name, measured, allowance) => {
  const appeared = [], grew = [], shrank = [], gone = [];
  for (const [rel, n] of measured) {
    const cap = allowance[rel];
    if (cap === undefined) appeared.push(`'${rel}': ${n}`);
    else if (n > cap) grew.push(`${rel}: ${cap} → ${n}`);
    else if (n < cap) shrank.push(`'${rel}': ${n}`);
  }
  for (const rel of Object.keys(allowance)) if (!measured.has(rel)) gone.push(rel);
  if (shrank.length) console.log(`  note: ${name} — lower these allowances:\n    ${shrank.join('\n    ')}`);
  assert.deepStrictEqual(appeared, [], `${name}: new sites — move the call behind the layer's seam, not into the allowance`);
  assert.deepStrictEqual(grew, [], `${name}: a listed file crosses the line more than it did`);
  assert.deepStrictEqual(gone, [], `${name}: drop these entries — the file no longer crosses`);
};

export const measure = (files, re, keepStrings = false) => {
  const m = new Map();
  for (const rel of files) { const n = count(stripped(rel, keepStrings), re); if (n) m.set(rel, n); }
  return m;
};
