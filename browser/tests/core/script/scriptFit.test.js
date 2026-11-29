// @fit's word lists against constants.json PAGE_FIT. Mirrors core/tests/script/scriptFit.test.cpp.
import test from 'node:test';
import assert from 'node:assert/strict';
import { parseScript } from '../../../js/core/script.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };

const lowered = (mode, anchor) => {
  const p = parseScript(`@fit ${mode} ${anchor}\n`);
  if (p.diagnostics.length || p.ops.length !== 1) return '?';
  return `${p.ops[0].strs[0]}|${p.ops[0].strs[1]}`;
};

test('@fit takes every PAGE_FIT mode and anchor, and nothing else', () => {
  const modes = Object.keys(constants.PAGE_FIT.modes);
  const anchors = Object.keys(constants.PAGE_FIT.anchors);
  for (const m of modes) for (const a of anchors) assert.equal(lowered(m, a), `${m}|${a}`);
  assert.equal(lowered('stretch', ''), '?');
  assert.equal(lowered('crop', ''), 'crop|');
});
