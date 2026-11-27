// The guards on the spec tree, run by `npm test` before Playwright: a test-count floor (Playwright
// can only be asked what it runs by running it, so this counts titled `test(` declarations — it
// catches a deleted spec, not an unexecuted one), the runner's blind spot — a spec no project's
// testMatch names reports neither pass nor skip — and a UI pin that would fail the next version bump.
import test from 'node:test';
import assert from 'node:assert';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import config from '../playwright.config.js';
import { maskVersion } from '../helpers/uiPin.js';

// A floor, not a pin: raise it when the suite grows a lot; additions must never trip it.
const TEST_FLOOR = 165;
// A titled `test(…)` or `.only`/`.skip`/`.fixme`/`.fail`; never a describe, a hook or a
// runtime `test.skip(cond)`.
const DECL = /^\s*test(?:\.(?:only|skip|fixme|fail))?\s*\(\s*['"`]/gm;
const E2E = fileURLToPath(new URL('../', import.meta.url));
const SKIP_DIRS = new Set(['node_modules', 'test-results', 'playwright-report', 'blob-report', '.playwright']);

const specs = (dir = '', out = []) => {
  for (const e of fs.readdirSync(path.join(E2E, dir), { withFileTypes: true })) {
    const rel = dir ? `${dir}/${e.name}` : e.name;
    if (e.isDirectory()) { if (!SKIP_DIRS.has(e.name)) specs(rel, out); }
    else if (e.name.endsWith('.spec.js')) out.push(rel);
  }
  return out.sort();
};

test('test-count floor: the spec tree still declares its cases', () => {
  let count = 0;
  for (const rel of specs()) count += (fs.readFileSync(path.join(E2E, rel), 'utf8').match(DECL) || []).length;
  assert.ok(count >= TEST_FLOOR, `e2e suite collapsed to ${count} declared tests, floor is ${TEST_FLOOR}`);
});

test('every spec is claimed by a playwright project', () => {
  const orphans = specs().filter((rel) => !config.projects.some((p) => p.testMatch.test(rel)));
  assert.deepStrictEqual(orphans, [], 'add a project testMatch in playwright.config.js, or move the spec');
});

test('no UI pin holds a literal app version, so a release bump moves none', () => {
  const pins = fs.readdirSync(path.join(E2E, 'pins'), { recursive: true }).filter((f) => f.endsWith('.json'));
  const nodes = pins.flatMap((f) => JSON.parse(fs.readFileSync(path.join(E2E, 'pins', f), 'utf8')).nodes
    .map((n) => ({ f, n, masked: maskVersion(n) })));
  assert.ok(nodes.some(({ n, masked }) => masked !== n), 'no pin holds an about line\'s version: the guard checks nothing');
  const literal = nodes.filter(({ n, masked }) => masked.text !== n.text).map(({ f, n }) => `${f} ${n.path}: "${n.text}"`);
  assert.deepStrictEqual(literal, [], 're-record the pins with UPDATE_PINS=1');
});
