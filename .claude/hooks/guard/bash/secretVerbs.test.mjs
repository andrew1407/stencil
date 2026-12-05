// A command that names a secret file reads it whatever its verb; only listing or testing one passes. The guard also
// trusts the inherited TMPDIR and Claude's own project memory folder. Run: node --test .claude/hooks/guard/bash/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { decide } from '../../guard.mjs';
import { ctx } from '../testCtx.mjs';

const E = '.e' + 'nv';
const bash = (command, c = ctx) => decide({ tool_name: 'Bash', tool_input: { command } }, c).decision;
const write = (file_path) => decide({ tool_name: 'Write', tool_input: { file_path } }, ctx).decision;
const read = (file_path) => decide({ tool_name: 'Read', tool_input: { file_path } }, ctx).decision;

test('any verb on a secret path denies', () => {
  for (const c of [`nl ${E}`, `diff ${E} /dev/null`, `source ${E}`, `cut -c1-9 server/${E}`, `rev ${E}`, `paste ${E}`,
    `zip x.zip ${E}`, `tac server/${E}.local`, `dd if=${E}`, `vim ${E}`, `open -a TextEdit ${E}`,
    `git diff --no-index /dev/null ${E}`, `while read l; do echo $l; done < ${E}`, 'cat ~/.netrc', 'cat ~/.npmrc',
    'cat ~/.kube/config', 'cat ~/.config/gh/hosts.yml']) {
    assert.equal(bash(c), 'deny', c);
  }
});

test('listing or testing a secret path still passes', () => {
  for (const c of [`ls -la ${E}`, `test -f server/${E}`, `[ -e ${E} ]`, `git check-ignore ${E}`, `git ls-files ${E}`]) {
    assert.equal(bash(c), 'allow', c);
  }
});

test('the new secret files deny for Read too', () => {
  for (const p of ['~/.netrc', '~/.npmrc', '~/.kube/config', '~/.config/gh/hosts.yml', '~/.git-credentials']) {
    assert.equal(read(p), 'deny', p);
  }
});

test('a write through the inherited TMPDIR is a temp write', () => {
  const withTmp = { ...ctx, env: { TMPDIR: '/var/folders/ab/T/' } };
  assert.equal(bash('cd /elsewhere && node x.mjs > $TMPDIR/out.json', withTmp), 'allow');
  assert.equal(bash('cd /elsewhere && node x.mjs > $TMPDIR/out.json'), 'ask');
});

test("Claude's project memory folder is writable without asking; the rest of ~/.claude is not", () => {
  assert.equal(write('/home/user/.claude/projects/-repo/memory/note.md'), 'allow');
  assert.equal(write('/home/user/.claude/settings.json'), 'ask');
  assert.equal(write('/home/user/.claude/projects/-repo/memory/../../../settings.json'), 'ask');
});
