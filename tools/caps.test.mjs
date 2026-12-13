// Unit tests for the caps.mjs beside this file over synthetic inputs, plus the live repo under --check,
// and the exit status CI trusts from each live-tree check (caps, docPaths, commentPaths).
// Run: node --test tools/caps.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, mkdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';
import { breaches, commentLines, folderUnits, isSource, kindNameBreaches, kindNamed, lineCount, scanTree, unitOf } from './caps.mjs';

test('lineCount counts lines as wc does, a missing final newline included', () => {
  assert.equal(lineCount(''), 0);
  assert.equal(lineCount('a\n'), 1);
  assert.equal(lineCount('a\nb'), 2);
  assert.equal(lineCount('a\n\nb\n'), 3);
});

test('vendored, generated and build output are not sources', () => {
  for (const f of ['core/third_party/doctest.h', 'server/vendor/x/y.go', 'cli/zig-pkg/a/stb_image.h',
    'common/fixtures/llm/opPlan/generated/x.js', 'vscode-extension/typings/stencil.d.ts',
    'browser/js/wasm/stencilCore.js', 'desktop/build/moc_x.cpp', 'browser/README.md']) {
    assert.equal(isSource(f), false, f);
  }
  for (const f of ['browser/js/ui/a.js', 'browser/js/ui/a.d.ts', 'desktop/src/a.qss', 'cli/src/a.zig']) {
    assert.equal(isSource(f), true, f);
  }
});

test('a module and its .d.ts, a header and its bodies, are one unit each', () => {
  const headers = new Set(['dragPasteboard', 'guiHelpers']);
  assert.equal(unitOf('ui/a.d.ts', headers), 'a');
  assert.equal(unitOf('ui/a.js', headers), 'a');
  assert.equal(unitOf('support/dragPasteboardMac.mm', headers), 'dragPasteboard');
  assert.equal(unitOf('support/guiHelpersColor.cpp', headers), 'guiHelpersColor');
  assert.equal(unitOf('support/shareMac.mm', headers), 'shareMac');
  const units = folderUnits(['d/a.js', 'd/a.d.ts', 'd/x.hpp', 'd/x.cpp', 'd/xWin.cpp', 'd/b_test.go',
    'd/tests/t.js', 'd/c.go']);
  assert.deepEqual(units.find((u) => u.dir === 'd'), { dir: 'd', units: 3 });
  assert.equal(units.some((u) => u.dir === 'd/tests'), false);
});

test('a leading doc banner is not a body comment; later comment-only lines are', () => {
  const src = '// banner one\n// banner two\n\nimport x from "y";\n// body\nconst a = 1; // trailing\n/* b\n c */\n';
  assert.deepEqual(commentLines(src, 'js'), { body: 3, lines: 8 });
  assert.deepEqual(commentLines('# banner\nx = "#"  # trailing\n# body\n', 'py'), { body: 1, lines: 3 });
  assert.deepEqual(commentLines('/* banner */\na { b: c; }\n/* body */\n', 'css'), { body: 1, lines: 3 });
});

test('a file named for a kind is a breach unless frozen, and a renamed one leaves the list', () => {
  for (const f of ['a/fooHelpers.hpp', 'a/shared.js', 'a/layout-helpers.test.js', 'a/emit/common.zig', 'a/utils.js', 'a/xShared.cpp']) assert.ok(kindNamed(f), f);
  for (const f of ['a/commonPaths.js', 'a/sharedLink.js', 'a/chatDockParts.hpp', 'a/miscue.js', 'a/utilsRow.js']) assert.ok(!kindNamed(f), f);
  assert.deepEqual(kindNameBreaches(['a/shared.js', 'a/shared.d.ts', 'a/aHelpers.hpp'], ['a/shared.js']).map((b) => b.where), ['a/aHelpers.hpp']);
  assert.deepEqual(kindNameBreaches(['a/rows.js'], ['a/rows.js']).map((b) => b.limit), ['drop its tools/kindNames.json entry']);
});

test('breaches names each rule over a synthetic tree', async () => {
  const root = mkdtempSync(path.join(tmpdir(), 'caps-'));
  try {
    mkdirSync(path.join(root, 'big'));
    mkdirSync(path.join(root, 'wide'));
    writeFileSync(path.join(root, 'big/long.js'), 'x;\n'.repeat(231));
    writeFileSync(path.join(root, 'big/ok.js'), 'x;\n'.repeat(230));
    const wide = Array.from({ length: 13 }, (_, i) => `wide/m${i}.js`);
    for (const f of wide) writeFileSync(path.join(root, f), 'export const a = 1;\n');
    writeFileSync(path.join(root, 'big/chatty.js'), `x;\n${'// note\n'.repeat(400)}`);
    const found = await breaches(root, ['big/long.js', 'big/ok.js', 'big/chatty.js', ...wide]);
    assert.deepEqual(found.map((b) => [b.kind, b.where]).sort(),
      [['comments', 'big'], ['lines', 'big/chatty.js'], ['lines', 'big/long.js'], ['units', 'wide']]);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test('the live repo is within every cap', async () => {
  const root = fileURLToPath(new URL('..', import.meta.url));
  assert.deepEqual((await scanTree(root)).map((b) => `${b.where}  ${b.kind} ${b.value} (limit ${b.limit})`), []);
});

// CI trusts each live-tree check's exit status, not its printout: with --check a breach must exit 1,
// a clean tree 0, and without --check a report never fails the run. Each case is a scratch git tree.
const TOOLS = path.dirname(fileURLToPath(import.meta.url));

const tree = (files) => {
  const dir = mkdtempSync(path.join(tmpdir(), 'checkExit-'));
  for (const [rel, text] of Object.entries(files)) {
    mkdirSync(path.dirname(path.join(dir, rel)), { recursive: true });
    writeFileSync(path.join(dir, rel), text);
  }
  for (const args of [['init', '-q'], ['add', '-A']]) spawnSync('git', args, { cwd: dir });
  return dir;
};

const status = (tool, dir, args) => spawnSync(process.execPath, [path.join(TOOLS, tool), ...args], { cwd: dir }).status;

const lines = (n) => Array.from({ length: n }, (_, i) => `// line ${i + 1}`).join('\n') + '\n';

const CASES = [
  ['caps.mjs', { 'browser/js/big.js': lines(300) }, { 'browser/js/small.js': lines(10) }],
  ['docPaths.mjs', { 'README.md': 'See `browser/js/gone.js` for it.\n' }, { 'README.md': 'Nothing named here.\n' }],
  ['commentPaths.mjs', { 'browser/js/a.js': '// The twin lives in browser/js/gone.js.\nexport const a = 1;\n' },
    { 'browser/js/a.js': '// No path named here.\nexport const a = 1;\n' }],
];

for (const [tool, broken, clean] of CASES) {
  test(`${tool}: --check exits 1 on a breach and 0 on a clean tree; a bare report exits 0`, () => {
    const bad = tree(broken);
    const good = tree(clean);
    try {
      assert.equal(status(tool, bad, ['--check']), 1);
      assert.equal(status(tool, bad, []), 0);
      assert.equal(status(tool, good, ['--check']), 0);
    } finally {
      rmSync(bad, { recursive: true, force: true });
      rmSync(good, { recursive: true, force: true });
    }
  });
}
