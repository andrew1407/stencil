// The guard follows a `cd` the command is sure to have run (guard/bash/cwd.mjs) when it judges where a relative write lands,
// and no other: a write it cannot place stays judged from the repo root, as before. Run: node --test .claude/hooks/guard/bash/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { decide } from '../../guard.mjs';
import { cwdAt } from './cwd.mjs';
import { ctx } from '../testCtx.mjs';

const bash = (command) => decide({ tool_name: 'Bash', tool_input: { command } }, ctx).decision;
const at = (cmd) => cwdAt(cmd, cmd.indexOf('>'), ctx);

test('a write after `cd DIR &&` lands from DIR', () => {
  assert.equal(at('cd /tmp/x/build && ./run > ../out.txt'), '/tmp/x/build');
  assert.equal(at('cd /tmp/x && cd build && make && ./run > ../out.txt'), '/tmp/x/build');
  assert.equal(at('cd desktop && ./run > out.txt'), '/repo/desktop');
  assert.equal(at('cmake --build b | grep error; cd /tmp/x/build && QT=1 ./run > ../pins.out 2>&1'), '/tmp/x/build');
});

test('a scratch build writing beside itself is no longer asked about', () => {
  assert.equal(bash('cd /private/tmp/s/build-narrow && ./stencil_uipins > ../pins.out 2>&1'), 'allow');
  assert.equal(bash('cd /tmp/s/build && cp report.txt ../report.txt'), 'allow');
  assert.equal(bash('cd /tmp/s/build && ./run | tee ../log.txt'), 'allow');
});

test('a cd that took the write outside the repo is still asked about', () => {
  assert.equal(bash('cd ~ && echo hi > notes.txt'), 'ask');
  assert.equal(bash('cd /etc && echo hi > hosts.bak'), 'ask');
  assert.equal(bash('cd /tmp/s && echo hi > ../../../etc/x'), 'ask');
  assert.equal(bash('cd desktop && echo hi > ../../x.txt'), 'ask');
});

test('a cd the write may run without leaves the repo root', () => {
  for (const cmd of [
    'cd /tmp/s; echo hi > ../x.txt',          // `;`: the write runs even if the cd failed
    'cd /tmp/s || echo hi > ../x.txt',        // `||`: it runs only if the cd failed
    'cd /tmp/s | echo hi > ../x.txt',         // a pipeline's cd moves only its own subshell
    '(cd /tmp/s && true); echo hi > ../x.txt',
    'cd /tmp/s && { echo hi > ../x.txt; }',
    'cd $DIR && echo hi > ../x.txt',          // a target the guard cannot name
    'cd /tmp/* && echo hi > ../x.txt',
    'cd - && echo hi > ../x.txt',
    'cd "/tmp/s" && echo hi > ../x.txt',
  ]) assert.equal(at(cmd), '/repo', cmd);
  assert.equal(bash('cd /tmp/s; echo hi > ../x.txt'), 'ask');
});

test('after an earlier cd that may not have run, a relative one is not followed', () => {
  assert.equal(at('cd /tmp/a; cd b && echo hi > ../x.txt'), '/repo');
  assert.equal(at('cd /tmp/a; cd /tmp/b && echo hi > ../x.txt'), '/tmp/b');
});

test('a redirect inside the cd itself, or a quoted `>`, is judged from the repo root', () => {
  assert.equal(at('cd /tmp/s > ../x.txt'), '/repo');
  assert.equal(bash('cd /tmp/s && echo "a > ../../x" > ok.txt'), 'allow');
});

const inDir = (command, cwd) => decide({ tool_name: 'Bash', tool_input: { command }, cwd }, ctx).decision;

test('a relative write is read from the directory the shell stands in, not the repo root', () => {
  assert.equal(inDir('cp /tmp/s/k ../browser/x.js', '/repo/desktop'), 'allow');
  assert.equal(inDir('cp /tmp/s/k ../x.js', '/repo/desktop/build'), 'allow');
  assert.equal(inDir('echo hi > notes.txt', '/home/user'), 'ask', 'a shell standing outside the repo writes outside it');
});

test('after a `;` cd, a write that lands inside from wherever the shell may be is allowed, else asked', () => {
  // The user report: a `cd build;` then a copy up into the source tree, run from desktop/: inside from either place.
  assert.equal(inDir('cd build; ./run; cp /tmp/s/k ../src/a.cpp', '/repo/desktop'), 'allow');
  assert.equal(inDir('cd build; cp /tmp/s/k ../../../x.txt', '/repo/desktop'), 'ask');
  assert.equal(inDir('cd /etc; cp /tmp/s/k hosts', '/repo/desktop'), 'ask', 'the cd may have run: /etc/hosts');
  assert.equal(bash('cd /tmp/s; echo hi > ../x.txt'), 'ask', 'from the repo root it is still outside');
});
