// Selector liveness for browser/css: every class and id a rule names is produced somewhere — the markup, a
// module or a shared config table. A name the code builds at run time (`ic-${name}`, `${prefix}-abtn`) matches
// one of BUILT below instead; a rule whose selector matches nothing is dead weight the pin would keep forever.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), '..');
const walk = (dir, re, out = []) => {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) { if (e.name !== 'node_modules' && e.name !== 'wasm') walk(p, re, out); }
    else if (re.test(e.name)) out.push(p);
  }
  return out;
};

// Names assembled from parts: the icon glyph, page-fit anchors, row roles, statuses, the script editor's
// token kinds, the Top-menu board's looks, the scrollbar axes, the console banner's cells.
const BUILT = [
  /^ic-/, /^pf-a-/, /^chat-msg-/, /^chat-dock-/, /^mm-/, /^notify-/, /^chat-dock-zone-/, /^chat-row-menu-btn-/,
  /^chat-status-/, /^conn-status-/, /^cli-/, /^stk-/, /^script-diag-/, /^tl-look-/, /^tl-placeholder-/,
  /^canvas-sb-/, /-abtn$/, /-row$/,
  // Matches nothing, but lifts vice's `:is(label, .settings-label)` to class weight; dropping it re-ranks that rule.
  /^settings-label$/,
];

const producers = () => [
  ...walk(path.join(ROOT, 'js'), /\.(js|json)$/),
  path.join(ROOT, 'index.html'),
  ...walk(path.join(ROOT, '..', 'common', 'config'), /\.json$/),
].map((f) => fs.readFileSync(f, 'utf8')).join('\n');

export const selectorNames = (css) => {
  const names = new Set();
  const src = css.replace(/\/\*[\s\S]*?\*\//g, '');
  for (const [, sel] of src.matchAll(/([^{}]+)\{/g)) {
    if (/^\s*(@|from\b|to\b|\d)/.test(sel)) continue;
    const bare = sel.replace(/\[[^\]]*\]/g, '').replace(/url\([^)]*\)/g, '');
    for (const [, kind, name] of bare.matchAll(/([.#])(-?[A-Za-z_][\w-]*)/g)) names.add(kind + name);
  }
  return names;
};

test('the scan reads class and id names out of selectors only', () => {
  const css = '/* .gone */ .a .b:hover, #c > .d[data-x=".e"] { color: #fff; }\n@media (x) { .f { top: 0; } }';
  assert.deepEqual([...selectorNames(css)].sort(), ['#c', '.a', '.b', '.d', '.f']);
});

test('every class and id a stylesheet names is produced by the app or built from a known part', () => {
  const hay = new Set(producers().match(/[\w-]+/g));
  const dead = [];
  for (const file of walk(path.join(ROOT, 'css'), /\.css$/)) {
    for (const name of selectorNames(fs.readFileSync(file, 'utf8'))) {
      const bare = name.slice(1);
      if (hay.has(bare) || BUILT.some((re) => re.test(bare))) continue;
      dead.push(`${path.relative(ROOT, file)}: ${name}`);
    }
  }
  assert.deepEqual(dead, [], 'remove the dead rule (and re-pin tests/pins/css.json), or name its producer in BUILT');
});
