// No skin's custom properties reference one another in a loop: a cycle makes every property on it invalid until a
// script lays one inline, so the page's first frame drew its controls clear (user report: feelstencil's --fl-tile).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { join } from 'node:path';

const root = fileURLToPath(new URL('../src/lib/', import.meta.url));
const cssFiles = (dir) => readdirSync(dir).flatMap((f) => {
  const p = join(dir, f);
  return statSync(p).isDirectory() ? cssFiles(p) : p.endsWith('.css') ? [p] : [];
});

// Per skin: each custom property → the properties its value (fallbacks included) reads.
const graphs = () => {
  const bySkin = new Map();
  for (const file of cssFiles(root)) {
    const css = readFileSync(file, 'utf8').replace(/\/\*[\s\S]*?\*\//g, '');
    for (const [, sel, body] of css.matchAll(/([^{}]+)\{([^{}]*)\}/g)) {
      const skin = sel.match(/data-skin="(\w+)"/)?.[1];
      if (!skin) continue;
      const g = bySkin.get(skin) ?? new Map();
      bySkin.set(skin, g);
      for (const [, name, value] of body.matchAll(/(--[\w-]+)\s*:\s*([^;]+)/g)) {
        const refs = [...value.matchAll(/var\(\s*(--[\w-]+)/g)].map((m) => m[1]);
        g.set(name, new Set([...(g.get(name) ?? []), ...refs]));
      }
    }
  }
  return bySkin;
};

const cyclesOf = (g) => {
  const state = new Map(), found = [];
  const visit = (n, path) => {
    if (state.get(n) === 1) { found.push([...path.slice(path.indexOf(n)), n].join(' → ')); return; }
    if (state.get(n) === 2 || !g.has(n)) return;
    state.set(n, 1);
    for (const r of g.get(n)) visit(r, [...path, n]);
    state.set(n, 2);
  };
  for (const n of g.keys()) visit(n, []);
  return found;
};

test('no skin stylesheet builds a custom property out of itself', () => {
  const bySkin = graphs();
  assert.ok(bySkin.size >= 8, `the skins are read (${bySkin.size})`);
  for (const [skin, g] of bySkin) assert.deepEqual(cyclesOf(g), [], skin);
});

test('the walk finds a cycle where there is one', () => {
  assert.deepEqual(cyclesOf(new Map([['--a', new Set(['--b'])], ['--b', new Set(['--a'])]])), ['--a → --b → --a']);
});
