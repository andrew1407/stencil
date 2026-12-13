// Structural lint: ONE module paints both script editors. The script window (ui/script/modal.js) and
// the context-menu flyout (ui/ctx/scriptEditor.js) must share the token painter (ui/script/highlight.js
// paintInto) and the editor wiring around it (ui/script/editor.js wireScriptEditor). A behaviour test
// paints the same tokens through two identical copies, so only the import graph can say there is one.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { filesUnder } from './helpers/moduleSource.js';
import { stripSource } from './helpers/layerLint.js';

const JS = fileURLToPath(new URL('../js', import.meta.url));
const MODULES = filesUnder(JS).map((f) => ({
  rel: path.relative(JS, f).split(path.sep).join('/'),
  code: stripSource(readFileSync(f, 'utf8'), true),
}));

// The painter, its one caller, and the two hosts that reach the painter only through that caller.
const PAINTER = { name: 'paintInto', home: 'ui/script/highlight.js', callers: ['ui/script/editor.js'] };
const WIRING = { name: 'wireScriptEditor', home: 'ui/script/editor.js', callers: ['ui/ctx/scriptEditor.js', 'ui/script/modal.js'] };

const defines = (code, name) => new RegExp(`(?:function\\s+${name}\\b|(?:const|let|var)\\s+${name}\\s*=)`).test(code);
const imports = (code, name) => new RegExp(`import\\s*\\{[^}]*\\b${name}\\b[^}]*\\}\\s*from\\s*'([^']+)'`).exec(code)?.[1] ?? null;
const resolve = (from, spec) => path.posix.normalize(path.posix.join(path.posix.dirname(from), spec));

for (const { name, home, callers } of [PAINTER, WIRING]) {
  test(`${name} is defined once, in ${home}, and only ${callers.join(' and ')} import it — from there`, () => {
    assert.ok(MODULES.length > 500, 'the walk reaches the whole tree');
    const definers = MODULES.filter(({ code }) => defines(code, name)).map((m) => m.rel);
    assert.deepEqual(definers, [home], `a second ${name} is a second painter the two editors could split over`);
    const importers = MODULES.filter(({ code }) => imports(code, name) !== null)
      .map(({ rel, code }) => [rel, resolve(rel, imports(code, name))]).sort();
    assert.deepEqual(importers, callers.map((c) => [c, home]).sort(), `${name} is reached from ${home} by exactly these`);
  });
}

test('the two editor hosts never paint for themselves: neither imports the highlighter', () => {
  for (const host of WIRING.callers) {
    const { code } = MODULES.find((m) => m.rel === host);
    assert.doesNotMatch(code, /from\s*'[^']*highlight\.js'/, `${host} must paint through ${WIRING.home}`);
  }
});
