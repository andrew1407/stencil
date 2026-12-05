// Parity coverage for the .stc engine (core/script/, reached through the handle wrappers
// in js/core/scriptHandles.js). wasm-parity.test.js pins the pure ops; this one pins the
// language: the compiled C++ and the hand-written JS fallback must lower every fixture in
// the shared corpus to the same op stream and report the same diagnostics for it. Node
// loads the ES glue and its .wasm directly.
import { test, before } from 'node:test';
import assert from 'node:assert';
import { existsSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

import { core } from '../../js/core/abi/stencilCore.js';
import { parseScript, scriptDiagnostics, scriptDump } from '../../js/core/script.js';
import { readScriptCases } from '../helpers/scriptCases.js';

// Generated artifact (gitignored) — skip rather than fail when it has not been built.
const MODULE_BUILT = ['stencilCore.js', 'stencilCore.wasm'].every((f) => existsSync(fileURLToPath(new URL(`../../js/wasm/${f}`, import.meta.url))));
const wtest = MODULE_BUILT ? test : test.skip;

const CASES = readScriptCases();
const source = (c) => c.script;

// The call-site span each diagnostic carries, which the dump text has no field for.
const relatedOf = (p) => p.diagnostics.map((d) => d.related ?? null);
// What an editor paints by; the lexeme is the fallback's alone.
const spansOf = (p) => p.tokens.map(({ kind, line, col, len }) => [kind, line, col, len]);
const NESTED = '@stencil inner:\n  @line (0,0)\n\n@stencil outer:\n  @use stencil inner\n\n'
  + '@source a.png:\n  @use stencil outer\n  @use stencil outer\n';

// Captured BEFORE wasm is installed, so these are the hand-written fallback's results.
const jsRef = CASES.map((c) => {
  const p = parseScript(c.script);
  return { dump: scriptDump(p), diags: scriptDiagnostics(p), errors: p.errorCount, related: relatedOf(p), spans: spansOf(p) };
});
const jsNested = relatedOf(parseScript(NESTED));

before(async () => {
  if (!MODULE_BUILT) return;
  const ok = await core.init();
  assert.strictEqual(ok, true, 'wasm core must load in Node (ES glue + .wasm)');
});

wtest('the corpus is what both sides are measured against', () => {
  assert.ok(CASES.length >= 40, `the corpus shrank to ${CASES.length}`);
});

wtest('wasm lowers every fixture exactly as the JS fallback does', () => {
  CASES.forEach((c, i) => {
    const program = parseScript(c.script);
    assert.strictEqual(scriptDump(program), jsRef[i].dump, `dump ${c.name}`);
    assert.strictEqual(scriptDiagnostics(program), jsRef[i].diags, `diagnostics ${c.name}`);
    assert.strictEqual(program.errorCount, jsRef[i].errors, `errorCount ${c.name}`);
  });
});

wtest('a template-body diagnostic crosses with the same call-site span on both sides', () => {
  CASES.forEach((c, i) => {
    assert.deepStrictEqual(relatedOf(parseScript(c.script)), jsRef[i].related, `related ${c.name}`);
  });
  assert.ok(jsRef.some((r) => r.related.some(Boolean)), 'the corpus holds a template-body error');
  assert.deepStrictEqual(relatedOf(parseScript(NESTED)), jsNested);
  assert.deepStrictEqual(jsNested, [{ line: 8, col: 3, len: 4 }]);
});

wtest('the blocks and ops cross the ABI with their structure intact', () => {
  const program = parseScript(CASES.find((c) => c.name === 'tour-multi-source').script);
  assert.equal(program.blocks.length, 5);
  assert.equal(program.blocks[0].kind, 'url');
  assert.equal(program.blocks[3].kind, 'dir');
  assert.equal(program.blocks[4].kind, 'glob');
  const crop = parseScript('@source a.png:\n  @crop 10%\n').ops[1];
  assert.deepStrictEqual(crop.toks, ['10%', '-10%', '10%', '-10%']);
  assert.equal(crop.editIndex, 1);
});

wtest('every fixture lexes to the same token spans on both sides', () => {
  CASES.forEach((c, i) => assert.deepStrictEqual(spansOf(parseScript(c.script)), jsRef[i].spans, `tokens ${c.name}`));
  assert.ok(jsRef.some((r) => r.spans.length > 50), 'the corpus holds a long token stream');
});

wtest('the token stream crosses with the spans an editor colours by', () => {
  const program = parseScript('@source a.png:\n  @filter #ccc # tail\n');
  const kinds = program.tokens.map((t) => t.kind);
  assert.ok(kinds.includes('directive'));
  assert.ok(kinds.includes('color'));
  assert.ok(kinds.includes('comment'));
  for (const t of program.tokens) {
    assert.ok(t.line >= 1 && t.col >= 1 && t.len >= 0, 'every token carries a usable span');
  }
});

wtest('the wasm handle is released, so repeated parses do not leak', () => {
  const src = CASES.find((c) => c.name === 'tour-crop').script;
  const first = scriptDump(parseScript(src));
  // Alternating texts miss script.js's one-entry memo, so all 200 reach the core.
  for (let i = 0; i < 200; i += 1) parseScript(i % 2 ? `${src}\n` : src);
  assert.strictEqual(scriptDump(parseScript(src)), first);
});

// Captured before wasm loads, like jsRef: the fallback keeps every op string whole.
const NUL_SRC = '@source a.png:\n  @layout "a\u0000b.json" replace\n  @save "o\u0000ut.png"\n';
const jsNulOps = parseScript(NUL_SRC).ops.map(({ strs, toks, nums }) => ({ strs, toks, nums }));

wtest('an op string crosses whole, an embedded NUL included, as the fallback keeps it', () => {
  const ops = parseScript(NUL_SRC).ops.map(({ strs, toks, nums }) => ({ strs, toks, nums }));
  assert.deepStrictEqual(ops, jsNulOps);
  assert.ok(ops.some((o) => o.strs.includes('a\u0000b.json')));
});
