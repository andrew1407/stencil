// tools/twins.json against the parity tests that enforce it: every pair in step, and the manifest
// naming exactly the pairs those tests read (their tables are parsed, never run). Run:
//   node --test tools/syncTwins.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { lstatSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { declaration, declarationShape, hookNote, itemsOf, loadManifest, normalizePort, regeneratePort } from './syncTwins.mjs';

const ROOT = fileURLToPath(new URL('..', import.meta.url));
const src = (rel) => readFileSync(path.join(ROOT, rel), 'utf8');
const rel = (from, spec) => path.posix.normalize(path.posix.join(path.posix.dirname(from), spec));
const between = (text, open, close = '\n];') => text.slice(text.indexOf(open), text.indexOf(close, text.indexOf(open)));
const manifest = await loadManifest();
const key = (r) => `${r.from} -> ${r.to}`;

// ── the pair tables, read out of each parity test ───────────────
const PORT = 'browser-extension/tests/portParity.test.js';
const FUNCS = 'browser-extension/tests/portParityFunctions.test.js';
const DATA = 'browser-extension/tests/dataParity.test.js';
const PARSER = 'vscode-extension/tests/parserParity.test.js';
const VSCODE_DATA = 'vscode-extension/tests/dataParity.test.js';
const LAYERS = 'vscode-extension/tests/layerBoundary.test.js';
const PY = 'pystencil/tests/test_canonical_drift.py';

const portRows = () => [...between(src(PORT), 'const MANIFEST = [').matchAll(/\['(\w+)', '([^']+)', '([^']+)'\]/g)]
  .map(([, name, a, b]) => ({ name, from: rel(PORT, a), to: rel(PORT, b) }));

const functionRows = () => {
  const port = [...between(src(FUNCS), 'const FUNCTIONS = [').matchAll(/\['(\w+)', '([^']+)', '([^']+)',\s*\[([^\]]*)\]\]/g)]
    .map(([, name, a, b, list]) => ({ name, from: rel(FUNCS, a), to: rel(FUNCS, b), names: [...list.matchAll(/'(\w+)'/g)].map((m) => m[1]) }));
  const t = src(PARSER);
  const dir = (v) => rel(PARSER, new RegExp(`const ${v} = fileURLToPath\\(new URL\\('([^']+)'`).exec(t)[1]);
  const index = { name: 'parserIndex', from: dir('CORE') + /\$\{CORE\}(\w+\.js)/.exec(t)[1],
    to: dir('PARSER') + /\$\{PARSER\}(\w+\.js)/.exec(t)[1],
    names: [.../for \(const name of \[([^\]]+)\]\)/.exec(t)[1].matchAll(/'(\w+)'/g)].map((m) => m[1]) };
  const l = src(LAYERS);
  const scan = { name: 'layerScan', from: rel(LAYERS, /new URL\('([^']+)', import\.meta\.url\)/.exec(l)[1]), to: LAYERS,
    names: [.../for \(const name of \[([^\]]+)\]\)/.exec(l)[1].matchAll(/'(\w+)'/g)].map((m) => m[1]) };
  return [...port, index, scan];
};

// The server's generated copies are the ones a drift test pins with canon.Pin: its argument names the
// original under common/, and the copy is the file the package embeds under that variable.
const goCopies = () => {
  const walk = (d) => readdirSync(path.join(ROOT, d), { withFileTypes: true })
    .flatMap((e) => (e.isDirectory() ? walk(`${d}/${e.name}`) : e.name.endsWith('.go') ? [`${d}/${e.name}`] : []));
  const files = walk('server');
  return files.filter((f) => f.endsWith('_test.go')).flatMap((f) =>
    [...src(f).matchAll(/canon\.Pin\(t, "([^"]+)", (\w+)\)/g)].map(([, rel, asset]) => {
      const dir = path.posix.dirname(f);
      const embed = files.filter((g) => path.posix.dirname(g) === dir)
        .map((g) => new RegExp(`//go:embed (\\S+)\\nvar ${asset}\\b`).exec(src(g))).find(Boolean);
      assert.ok(embed, `${f} pins ${asset}, which no file of its package embeds`);
      return { from: `common/${rel}`, to: `${dir}/${embed[1]}` };
    }));
};

// pystencil's generated copies are the tables build_data.py syncs (FILES), each landing under _data/
// by its basename; test_canonical_drift.py proves the sync writes and restores them.
const PY_SYNC = 'pystencil/build_data.py';
const pyCopies = () => {
  const files = /FILES = \(([^)]*)\)/.exec(src(PY_SYNC))[1];
  assert.match(src(PY), /build_data\.sync\(/, 'test_canonical_drift.py no longer drives the sync');
  return [...files.matchAll(/"([^"]+)"/g)].map(([, f]) => ({ from: `common/config/${f}`, to: `pystencil/pystencil/_data/${path.posix.basename(f)}` }));
};

const dataCopies = () => {
  const t = src(DATA);
  const copies = [...t.matchAll(/extension: \(\) => canonical\('([^']+)'\),\s*canonical: \(\) => canonical\('([^']+)'\)/g)]
    .map(([, ext, canon]) => ({ from: rel(DATA, canon), to: rel(DATA, ext) }));
  const picks = [...t.matchAll(/extension: \(\) => canonical\('([^']+)'\),\s*canonical: \(\) => \{\s*const \{ ([\w, ]+) \} = canonical\('([^']+)'\)/g)]
    .map(([, ext, keys, canon]) => ({ from: rel(DATA, canon), to: rel(DATA, ext), keys: keys.split(/,\s*/) }));
  return { copies, picks };
};

// The logo files svgArt pins against the brand master; a symlink carries no copy to keep in step.
const SVG = 'browser/tests/config/svgArt.test.js';
const logoCopies = () => {
  const t = src(SVG);
  const fromBrowser = (spec) => path.posix.normalize(path.posix.join('browser', spec));   // svgArt reads from browser/
  const from = fromBrowser(/const onDisk = elements\(read\('([^']+)'\)\);\n\s+for/.exec(t)[1]);
  return [.../for \(const copy of \[([^\]]+)\]\)/.exec(t)[1].matchAll(/'([^']+)'/g)]
    .map((m) => ({ from, to: fromBrowser(m[1]) }))
    .filter((r) => !lstatSync(path.join(ROOT, r.to)).isSymbolicLink());
};

// A `const DATA = [[name, original, copy], …]` table, as the vscode-extension parity tests write it.
const dataTable = (file) => [...between(src(file), 'const DATA = [', '];').matchAll(/\['[\w.]+', '([^']+)', '([^']+)'\]/g)]
  .map(([, a, b]) => ({ from: rel(file, a), to: rel(file, b) }));

const parserCopies = () => {
  const t = src(PARSER);
  const tree = { from: rel(PARSER, /const BROWSER = fileURLToPath\(new URL\('([^']+)'/.exec(t)[1]),
    to: rel(PARSER, /const COPIES = fileURLToPath\(new URL\('([^']+)'/.exec(t)[1]) };
  return { tree, data: dataTable(PARSER) };
};

// ── the manifest is the union of those tables, no more and no less ──
test('every copy and pick the drift tests pin is in the manifest, and nothing else', () => {
  const d = dataCopies();
  const tested = [...d.copies, ...pyCopies(), ...goCopies(), ...parserCopies().data, ...dataTable(VSCODE_DATA), ...logoCopies()]
    .map(key).sort();
  assert.ok(tested.length >= 10, `only ${tested.length} copies parsed — a table's shape changed`);
  assert.deepEqual([...manifest.copies, ...manifest.generated].map(key).sort(), tested);
  assert.deepEqual(manifest.generated.map(key).sort(), [...pyCopies(), ...goCopies()].map(key).sort(),
    'pystencil and server build their copies; only the extensions keep checked-in ones');
  assert.deepEqual(manifest.picks.map((r) => ({ from: r.from, to: r.to, keys: r.keys })), d.picks);
});

test('the copied parser tree is the one parserParity pins', () => {
  assert.deepEqual(manifest.trees.map(key), [key(parserCopies().tree)]);
});

test('every whole-file port and per-function port portParity pins is in the manifest', () => {
  assert.deepEqual(manifest.ports.map(({ name, from, to }) => ({ name, from, to })), portRows());
  assert.deepEqual(manifest.functions.map(({ name, from, to, names }) => ({ name, from, to, names })), functionRows());
});

test('every pair in the manifest is in step now', async () => {
  const drifted = (await Promise.all(itemsOf(manifest).map(async (i) => [i.label, await i.drift()]))).filter(([, d]) => d.length);
  assert.deepEqual(drifted, [], 'run `node tools/syncTwins.mjs` to re-copy from the originals');
});

test('declaration reads past regex literals and block comments, and finds an inline copy', () => {
  const src = "export const f = (s) => {\n  const re = /url\\((['\"]?)\\)/g; /* } */\n  return s.replace(/\\//g, '_');\n};\nconst g = 1;\n";
  assert.equal(declaration(src, 'f').split('\n').length, 4);
  const inline = '(() => {\n  const f = (s) => {\n    return s;\n  };\n})();\n';
  assert.equal(declarationShape(declaration(inline, 'f')), 'const f = (s) => {\n  return s;\n};');
  assert.equal(declarationShape('export const x = 1;'), 'const x = 1;', 'export is placement');
});

// ── the sync itself, on a scratch tree ──────────────────────────
test('a port keeps its header and its own import spellings; the body follows the original', () => {
  const original = '// browser header\nimport { a } from \'../../utils/a.js\';\nexport const x = a + 2;\n';
  const copy = '// extension header\n// second line\n\nimport { a } from \'../a.js\';\nexport const x = a + 1;\n';
  const { text, missing } = regeneratePort(original, copy);
  assert.deepEqual(missing, []);
  assert.equal(text, '// extension header\n// second line\n\nimport { a } from \'../a.js\';\nexport const x = a + 2;\n');
  assert.equal(normalizePort(text), normalizePort(original));
  assert.deepEqual(regeneratePort('import { b } from \'./b.js\';\n', copy).missing, ['./b.js']);
});

test('sync brings every kind of row back in step, and --check sees it first', async (t) => {
  const root = mkdtempSync(path.join(tmpdir(), 'syncTwins-'));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  const put = (p, t) => { mkdirSync(path.dirname(path.join(root, p)), { recursive: true }); writeFileSync(path.join(root, p), t); };
  put('a/c.json', '{"k":1}\n'); put('b/c.json', '{"k":0}\n');
  put('a/p.json', '{"x":"1","y":"2"}\n'); put('b/p.json', '{}\n');
  put('a/t/one.js', 'one\n'); put('b/t/one.js', 'old\n'); put('b/t/gone.js', 'orphan\n');
  put('a/f.js', 'export const f = () => {\n  return 2;\n};\n');
  put('b/f.js', '// mine\nexport const f = () => {\n  return 1;\n};\nexport const g = 0;\n');
  const m = { copies: [{ from: 'a/c.json', to: 'b/c.json' }], picks: [{ from: 'a/p.json', to: 'b/p.json', keys: ['y'] }],
    trees: [{ from: 'a/t/', to: 'b/t/', ext: ['.js'] }], ports: [],
    functions: [{ name: 'f', from: 'a/f.js', to: 'b/f.js', names: ['f'] }] };
  const items = itemsOf(m, root);
  const drifts = () => Promise.all(items.map((i) => i.drift()));
  assert.equal((await drifts()).filter((d) => d.length).length, 4);
  for (const i of items) await i.sync();
  assert.deepEqual(await drifts(), [[], [], [], []]);
  assert.equal(readFileSync(path.join(root, 'b/p.json'), 'utf8'), '{\n  "y": "2"\n}\n');
  assert.equal(existsSync(path.join(root, 'b/t/gone.js')), false);
  assert.match(readFileSync(path.join(root, 'b/f.js'), 'utf8'), /^\/\/ mine\n[\s\S]*return 2;[\s\S]*export const g = 0;\n$/);
});

test('the PostToolUse note names a drifted original, a hand-edited copy, and stays quiet otherwise', async (t) => {
  const root = mkdtempSync(path.join(tmpdir(), 'syncTwinsHook-'));
  t.after(() => rmSync(root, { recursive: true, force: true }));
  const put = (p, t) => { mkdirSync(path.dirname(path.join(root, p)), { recursive: true }); writeFileSync(path.join(root, p), t); };
  put('tools/twins.json', JSON.stringify({ copies: [{ from: 'a/c.json', to: 'b/c.json' }], picks: [], trees: [], ports: [], functions: [] }));
  put('a/c.json', '1\n'); put('b/c.json', '1\n'); put('a/other.js', '');
  const note = (file) => hookNote({ tool_input: { file_path: file } }, root);
  assert.equal(await note(path.join(root, 'a/c.json')), null);
  put('a/c.json', '2\n');
  assert.match(await note(path.join(root, 'a/c.json')), /^a\/c\.json has twins out of step \(b\/c\.json\)/);
  assert.match(await note('b/c.json'), /^b\/c\.json is a copy of a\/c\.json/);
  assert.equal(await note(path.join(root, 'a/other.js')), null);
  assert.equal(await note('/elsewhere/x.js'), null);
  assert.equal(await hookNote({}, root), null);
});
