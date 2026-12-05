// The wasm export split: every op the app reaches at runtime is a required export, and a stale
// artifact that lacks only a parity-only wrapper keeps every other op.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join, resolve, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { RUNTIME_EXPORTS, PARITY_EXPORTS, missingExports, droppedParityOps } from '../../../js/core/abi/coreExports.js';
import { readCore, opplanWasmExports } from '../../helpers/opplanAbi.js';
import { core } from '../../../js/core/abi/stencilCore.js';

const JS = resolve(dirname(fileURLToPath(import.meta.url)), '../../../js');
const walk = (dir, out = []) => {
  for (const name of readdirSync(dir)) {
    const full = join(dir, name);
    if (statSync(full).isDirectory()) { if (name !== 'wasm' && name !== 'abi') walk(full, out); }
    else if (name.endsWith('.js')) out.push(full);
  }
  return out;
};

test('every core.op / core.bind the app calls has its export in RUNTIME_EXPORTS', () => {
  const used = new Set();
  for (const file of walk(JS))
    for (const m of readFileSync(file, 'utf8').matchAll(/core\.(?:op|bind)\('([A-Za-z]+)'/g)) used.add(m[1]);
  assert.ok(used.size > 10, 'the scan found the runtime ops');
  for (const op of used) assert.ok(RUNTIME_EXPORTS.includes(`stencil_${op}`), `${op} is reached at runtime`);
  for (const op of ['distToSegment', 'pageFormats', 'pixelToPageRaw'])
    assert.ok(!used.has(op), `${op} is parity-only, so the app must not reach it`);
});

test('a module missing only a parity-only export drops that op and nothing else', () => {
  const all = [...RUNTIME_EXPORTS, ...Object.values(PARITY_EXPORTS).flat()];
  const mod = Object.fromEntries(all.map((sym) => [`_${sym}`, () => 0]));
  assert.deepEqual(missingExports(mod, RUNTIME_EXPORTS), []);
  assert.deepEqual(droppedParityOps(mod), []);
  delete mod._stencil_pageFormats;
  delete mod._stencil_history_undo;
  assert.deepEqual(missingExports(mod, RUNTIME_EXPORTS), [], 'the runtime ops survive');
  assert.deepEqual(droppedParityOps(mod), ['pageFormats', 'state']);
});

test('a missing runtime export is reported, which rejects the core', () => {
  const mod = Object.fromEntries(RUNTIME_EXPORTS.map((sym) => [`_${sym}`, () => 0]));
  delete mod._stencil_pageDimensions;
  assert.deepEqual(missingExports(mod, RUNTIME_EXPORTS), ['stencil_pageDimensions']);
});

test('EXPORTED_FUNCTIONS in core/CMakeLists.txt names every runtime and parity export', () => {
  const list = /-sEXPORTED_FUNCTIONS=\[([^\]]*)\]/.exec(readCore('CMakeLists.txt'))?.[1] ?? '';
  const exported = new Set([...list.matchAll(/'_(\w+)'/g)].map((m) => m[1]));
  assert.ok(exported.has('stencil_parseHex'), 'read the wasm export list out of core/CMakeLists.txt');
  const wanted = [...RUNTIME_EXPORTS, ...Object.values(PARITY_EXPORTS).flat()];
  assert.deepEqual(wanted.filter((sym) => !exported.has(sym)), [], 'a fresh wasm build would lack these');
});

test('EXPORTED_FUNCTIONS names nothing the browser does not call, so wasm-ld drops the rest', () => {
  const list = /-sEXPORTED_FUNCTIONS=\[([^\]]*)\]/.exec(readCore('CMakeLists.txt'))?.[1] ?? '';
  const wanted = new Set([...RUNTIME_EXPORTS, ...Object.values(PARITY_EXPORTS).flat(), 'malloc', 'free']);
  const extra = [...list.matchAll(/'_(\w+)'/g)].map((m) => m[1]).filter((sym) => !wanted.has(sym));
  assert.deepEqual(extra, []);
});

// The op-plan validator stays out of the wasm build: no export list names core/wasmOpplanApi.cpp, so
// wasm-ld drops it. The loaded module's half is tests/wasm/wasm-exports-opplan.test.js.
const OPPLAN_OR_JSON = /opplan|json/i;
const ABI = opplanWasmExports();
const offending = (syms) => syms.filter((sym) => ABI.includes(sym) || OPPLAN_OR_JSON.test(sym));

const walkAll = (dir, out = []) => {
  for (const name of readdirSync(dir)) {
    const full = join(dir, name);
    if (statSync(full).isDirectory()) { if (name !== 'wasm') walkAll(full, out); }
    else if (name.endsWith('.js')) out.push(full);
  }
  return out;
};

test('the op-plan ABI has a wasm spelling, and EXPORTED_FUNCTIONS names none of it', () => {
  assert.ok(ABI.includes('stencil_opplanParse') && ABI.includes('stencil_opplanSchemaCreate'),
    `read the op-plan ABI out of abi/opplanShared.inc: ${ABI.join(', ')}`);
  const list = /-sEXPORTED_FUNCTIONS=\[([^\]]*)\]/.exec(readCore('CMakeLists.txt'))?.[1] ?? '';
  const exported = [...list.matchAll(/'_(\w+)'/g)].map((m) => m[1]);
  assert.ok(exported.includes('stencil_parseHex') && exported.includes('stencil_scriptParse'),
    'read the wasm export list out of core/CMakeLists.txt');
  assert.deepEqual(offending(exported), [], 'an op-plan or JSON export keeps the validator in the module');
});

test('the browser asks the wasm core for no op-plan or JSON export', () => {
  const lists = { RUNTIME_EXPORTS, PARITY_EXPORTS: Object.values(PARITY_EXPORTS).flat() };
  for (const [name, syms] of Object.entries(lists)) {
    assert.ok(syms.includes('stencil_parseHex') || syms.includes('stencil_distToSegment'), `${name} was read`);
    assert.deepEqual(offending(syms), [], `${name} requires an op-plan or JSON export`);
  }
  assert.deepEqual(core.opNames.filter((op) => OPPLAN_OR_JSON.test(op)), [], 'core.opNames offers an op-plan op');
  // Nor does a module wrap one by name past those lists (a cwrap or ccall of its own).
  const spelled = walkAll(JS).flatMap((file) => [...readFileSync(file, 'utf8').matchAll(/\b_?(stencil_\w+)/g)]
    .map((m) => `${file.slice(JS.length + 1)}: ${m[1]}`));
  assert.ok(spelled.some((s) => s.endsWith(': stencil_scriptParse')), 'the scan sees the modules that wrap exports');
  assert.deepEqual(spelled.filter((s) => offending([s.split(': ')[1]]).length), []);
});
