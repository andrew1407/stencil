// A write through a variable the command set itself (guard/bash/vars.mjs) is judged at the path the variable names:
// a scratch folder passes, a path outside the repo asks. Run: node --test .claude/hooks/guard/bash/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { decide } from '../../guard.mjs';
import { expandVars, varsAt } from './vars.mjs';
import { ctx } from '../testCtx.mjs';

const bash = (command) => decide({ tool_name: 'Bash', tool_input: { command } }, ctx).decision;
const vars = (cmd) => Object.fromEntries(varsAt(cmd, cmd.length));

test('a top-level literal assignment is read, quoted or exported or not', () => {
  assert.deepEqual(vars('S=/tmp/x && A="/tmp/a b"; export B=\'/tmp/b\'; '), { S: '/tmp/x', A: '/tmp/a b', B: '/tmp/b' });
  assert.equal(expandVars('$S/out', new Map([['S', '/tmp/x']])), '/tmp/x/out');
  assert.equal(expandVars('${S}/out', new Map([['S', '/tmp/x']])), '/tmp/x/out');
  assert.equal(expandVars('$OTHER/out', new Map([['S', '/tmp/x']])), '$OTHER/out');
});

test('an assignment the guard cannot read names nothing', () => {
  assert.deepEqual(vars('S=$(mktemp -d); '), {});
  assert.deepEqual(vars('(S=/tmp/x); '), {});
  assert.deepEqual(vars('echo S=/tmp/x; '), {});
  assert.deepEqual(vars('S=/tmp/x; S=$OTHER; '), {});
});

test('a redirect into a scratch folder named by a variable is not asked about', () => {
  assert.equal(bash('S=/private/tmp/s/scratchpad && node run.mjs > $S/out.json 2>&1'), 'allow');
  assert.equal(bash('cd /repo/browser && S=/private/tmp/s/scratchpad && node --test > $S/br.out 2>&1; tail -5 $S/br.out; ' +
    'cd .. && git status --porcelain | head; cat > $S/sum.mjs <<\'EOF\'\nconst f = (a) => a + 1;\nEOF\nnode $S/sum.mjs'), 'allow');
  assert.equal(bash('export S=/tmp/s; cd /elsewhere; echo hi > "$S/out"'), 'allow');
  assert.equal(bash('S=/tmp/s; cp build/a.txt ${S}/a.txt'), 'allow');
});

test('a variable naming a path outside the repo asks, as the path itself would', () => {
  assert.equal(bash('X=/etc; echo hi > $X/hosts'), 'ask');
  assert.equal(bash('X=~/notes; cp README.md $X/copy.md'), 'ask');
  assert.equal(bash('cd /elsewhere; S=/tmp/s; S=$OTHER; echo hi > $S/out'), 'ask');
});
