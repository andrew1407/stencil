// Emitting a script for another surface: the picked extension, and never an overwrite the
// user did not confirm.
import test from 'node:test';
import assert from 'node:assert/strict';
import { writeFileSync } from 'node:fs';

import { openScript, withHost } from './helpers/commandHost.js';

test('emit hands the CLI the picked extension, and only that', async () => {
  await withHost({ quickPick: [{ label: '.pystc' }] }, async ({ calls, commands, dir, vscode }) => {
    const path = openScript(vscode, dir);
    await commands.emitScript();
    const line = calls.terminals[0].sent.at(-1);
    assert.ok(line.includes('--script '), 'the script it reads');
    assert.ok(line.includes('--script-emit '), 'the flag that writes');
    assert.ok(line.endsWith(path.replace(/\.stc$/, '.pystc')), 'beside the script, under its stem');
    assert.deepEqual(calls.picks[0].items.map((i) => i.label), ['.pystc', '.py', '.stcjs', '.js']);
  });
});

test('emit never overwrites unasked: a new file is guarded, an existing one asks first', async () => {
  await withHost({ quickPick: [{ label: '.py' }, { label: '.py' }, { label: '.py' }], warningAnswers: [undefined, 'Overwrite'] },
    async ({ calls, commands, dir, vscode }) => {
      const path = openScript(vscode, dir);
      await commands.emitScript();
      assert.ok(calls.terminals[0].sent.at(-1).includes('--no-clobber'), 'a fresh target is still guarded');
      const sentBefore = calls.terminals[0].sent.length;
      writeFileSync(path.replace(/\.stc$/, '.py'), '# hand-written\n');
      await commands.emitScript();
      assert.match(calls.warnings.at(-1), /demo\.py already exists/);
      assert.equal(calls.terminals[0].sent.length, sentBefore, 'declined: nothing runs');
      await commands.emitScript();
      const line = calls.terminals[0].sent.at(-1);
      assert.ok(!line.includes('--no-clobber') && line.includes('--script-emit '), 'confirmed: it overwrites');
    });
});

test('a cancelled emit pick spawns nothing', async () => {
  await withHost({ quickPick: [undefined] }, async ({ calls, commands, dir, vscode }) => {
    openScript(vscode, dir);
    await commands.emitScript();
    assert.equal(calls.terminals.length, 0);
  });
});
