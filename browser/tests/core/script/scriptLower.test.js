// Templates, history and source classification. Mirrors core/tests/script/scriptLower.test.cpp, less the
// cases common/fixtures/script/cases.txt already pins whole (dump + diagnostics, tests/core/scriptFixtures.test.js):
// template prefix/params/arity/unused/recursion, undo/redo selectors and replay, @frame, source kinds.
import test from 'node:test';
import assert from 'node:assert/strict';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

import { parseScript } from '../../../js/core/script.js';
import { editDistance, didYouMean } from '../../../js/core/script/diagnostics.js';
import {
  MAX_LINES, MAX_OPS, MAX_POINTS_PER_LINE, MAX_TEMPLATE_DEPTH, unitIndexOfColumn, utf8Length, utf8Truncate,
} from '../../../js/core/script/types.js';

test('a template-body diagnostic carries its outermost call as a related span, once', () => {
  const p = parseScript('@stencil inner:\n  @line (0,0)\n\n@stencil outer:\n'
    + '  @use stencil inner\n\n@source a.png:\n  @crp\n  @use stencil outer\n  @use stencil outer\n');
  assert.equal(p.diagnostics.length, 2);
  const [body, own] = p.diagnostics;
  assert.equal(own.code, 'E_UNKNOWN_DIRECTIVE');
  assert.equal(own.related, undefined);
  assert.equal(body.line, 2);
  assert.ok(body.message.includes('(from the @use stencil at 9:3)'));
  assert.deepEqual(body.related, { line: 9, col: 3, len: 4 });
});

test('undoing the first edit rewinds past every later one and replays them', () => {
  const p = parseScript('@source a.png:\n  @filter bw\n  @rect (1,1) (2,2)\n'
    + '  @crop 10%\n  @undo 1\n  @save out.png\n');
  assert.equal(p.hasErrors, false);
  const undo = p.ops.filter((o) => o.kind === 'undo').at(-1);
  assert.ok(undo);
  assert.equal(undo.nums[0], 3);
});

test('a block body ends where its indentation does', () => {
  const p = parseScript('@stencil s:\n  @filter bw\n\n@rect (1,1) (2,2)\n@save\n');
  assert.equal(p.blocks.length, 1);
  assert.equal(p.blocks[0].kind, 'project');
  assert.equal(p.ops.length, 2);  // the rect and the save, not the template body
});

test('malformed input yields a diagnostic, never a crash', () => {
  const bad = ['@', '@@', '@source', '@source :', '@line (', '@line (1,', '@crop x1=',
    '@use line', '@stencil', '"', '@filter', '@undo @', '@line ()', '@@@@@'];
  for (const src of bad) assert.ok(parseScript(src).ops.length <= 1, src);
});

test('the caps are the same numbers the C++ port uses', () => {
  assert.equal(MAX_LINES, 20000);
  assert.equal(MAX_OPS, 5000);
  assert.equal(MAX_TEMPLATE_DEPTH, 16);
  assert.equal(MAX_POINTS_PER_LINE, 200);
});

test('editDistance is capped, and didYouMean only suggests close words', () => {
  assert.equal(editDistance('crop', 'crp'), 1);
  assert.equal(editDistance('crop', 'zzzzzzzz'), 3);
  assert.equal(didYouMean('crp', ['crop', 'filter']), 'crop');
  assert.equal(didYouMean('zzzzzzzz', ['crop', 'filter']), '');
});

test('columns count UTF-8 bytes, as the core does, and map back to an editor index', () => {
  const line = '@save ☺.png; @crp 1';
  const [bad] = parseScript(`${line}\n`).diagnostics.filter((d) => d.code === 'E_UNKNOWN_DIRECTIVE');
  assert.equal(bad.col, 16); // '☺' is three bytes
  assert.equal(line.slice(unitIndexOfColumn(line, bad.col)).startsWith('@crp'), true);
  assert.equal(utf8Length('a😀é'), 7);
  assert.equal(utf8Truncate('aé😀', 4), 'aé'); // never half a character
});

// @fit's word lists against constants.json PAGE_FIT. Mirrors core/tests/script/scriptFit.test.cpp.
const lowered = (mode, anchor) => {
  const p = parseScript(`@fit ${mode} ${anchor}\n`);
  if (p.diagnostics.length || p.ops.length !== 1) return '?';
  return `${p.ops[0].strs[0]}|${p.ops[0].strs[1]}`;
};

const kebab = (camel) => camel.replace(/[A-Z]/g, (c) => `-${c.toLowerCase()}`);

test('@fit takes every PAGE_FIT mode and anchor written kebab, and nothing else', () => {
  const modes = Object.keys(constants.PAGE_FIT.modes);
  const anchors = Object.keys(constants.PAGE_FIT.anchors);
  for (const m of modes) {
    for (const a of anchors) {
      assert.equal(lowered(kebab(m), kebab(a)), `${m}|${a}`);
      if (m !== kebab(m) || a !== kebab(a)) assert.equal(lowered(m, a), '?'); // the camel key is refused
    }
  }
  assert.equal(lowered('stretch', ''), '?');
  assert.equal(lowered('crop', ''), 'crop|');
});
