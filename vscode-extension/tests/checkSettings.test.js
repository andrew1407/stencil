// The two switches over the check: stencil.checkOnSave decides whether a saved file reaches the
// CLI, stencil.checkOnType whether typing checks at all. Neither may leave a buffer unchecked.
import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { installVscodeStub, makeDocument, makeVscode } from './helpers/vscodeStub.js';
import { settled } from './helpers/settled.js';

const POSIX_ONLY = { skip: process.platform === 'win32' ? 'POSIX stub script' : false };
const TEXT = '@source a.png:\n    @crp 10%\n';

const withHost = async (settings, body) => {
  const { vscode, calls } = makeVscode({ settings });
  const host = installVscodeStub(vscode);
  try {
    return await body({ calls, vscode, diagnostics: await host.import('diagnostics.js') });
  } finally {
    host.restore();
  }
};

// A CLI answering with a code no parser can produce, so its absence from the answer is visible.
const withCli = async (settings, body, { sleep = 0 } = {}) => {
  const dir = mkdtempSync(join(tmpdir(), 'stencil-vsce-'));
  const script = join(dir, 'demo.stc');
  const cli = join(dir, 'stencil');
  writeFileSync(script, TEXT);
  writeFileSync(cli, `#!/bin/sh\nsleep ${sleep}\necho "$2:9:4: error: from the CLI [E_FROM_CLI]"\nexit 1\n`, { mode: 0o755 });
  try {
    await withHost({ 'stencil.cliPath': cli, ...settings },
      (booted) => body({ ...booted, document: makeDocument({ path: script, text: TEXT }) }));
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
};

test('checkOnSave on: a saved file is answered by the CLI', POSIX_ONLY, async () => {
  await withCli({}, async ({ diagnostics, document }) => {
    const [found] = await diagnostics.collect(document, { saved: true });
    assert.equal(found.code, 'E_FROM_CLI');
  });
});

test('checkOnSave off: nothing is spawned, and the copies answer instead', POSIX_ONLY, async () => {
  await withCli({ 'stencil.checkOnSave': false }, async ({ diagnostics, document }) => {
    const [found] = await diagnostics.collect(document, { saved: true });
    assert.equal(found.code, 'E_UNKNOWN_DIRECTIVE', 'a saved file is never left unchecked');
  });
});

test('checkOnType off: typing schedules no check at all', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const settings = { 'stencil.cliPath': '/nowhere/stencil', 'stencil.checkOnType': false };
  await withHost(settings, async ({ calls, diagnostics }) => {
    diagnostics.register({ subscriptions: [] });
    calls.events.change[0]({ document: makeDocument({ text: TEXT }) });
    t.mock.timers.tick(diagnostics.DEBOUNCE_MS * 2);
    await settled();
    assert.equal(calls.collections[0].entries.size, 0, 'nothing was checked while typing');
  });
});

test('typing in another language reads no setting and arms no timer', async () => {
  await withHost({ 'stencil.cliPath': '/nowhere/stencil' }, async ({ calls, diagnostics, vscode }) => {
    diagnostics.register({ subscriptions: [] });
    let reads = 0;
    const read = vscode.workspace.getConfiguration;
    vscode.workspace.getConfiguration = (...args) => { reads += 1; return read(...args); };
    calls.events.change[0]({ document: makeDocument({ text: TEXT, languageId: 'markdown' }) });
    assert.equal(reads, 0);
    calls.events.change[0]({ document: makeDocument({ text: TEXT }) });
    assert.equal(reads, 1, 'a .stc buffer still reads the switch');
  });
});

test('disposing the context cancels a pending typing check', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  await withHost({ 'stencil.cliPath': '/nowhere/stencil' }, async ({ calls, diagnostics }) => {
    const context = { subscriptions: [] };
    diagnostics.register(context);
    calls.events.change[0]({ document: makeDocument({ text: TEXT }) });
    for (const d of context.subscriptions) d.dispose?.();
    t.mock.timers.tick(diagnostics.DEBOUNCE_MS * 2);
    await settled();
    assert.equal(calls.collections[0].entries.size, 0, 'no check ran after deactivation');
  });
});

test('closing a document drops its squiggles and its pending typing check', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  await withHost({ 'stencil.cliPath': '/nowhere/stencil' }, async ({ calls, diagnostics }) => {
    diagnostics.register({ subscriptions: [] });
    const document = makeDocument({ text: TEXT, version: 1 });
    calls.events.change[0]({ document });
    calls.events.close[0](document);
    t.mock.timers.tick(diagnostics.DEBOUNCE_MS * 2);
    await settled();
    assert.equal(calls.collections[0].entries.size, 0, 'the debounced check was cancelled');
  });
});

test('a CLI check that finishes after the document closed adds no Problems back', POSIX_ONLY, async () => {
  await withCli({}, async ({ calls, diagnostics, document }) => {
    diagnostics.register({ subscriptions: [] });
    const pending = calls.events.open[0](document);
    document.isClosed = true;
    calls.events.close[0](document);
    await pending;
    assert.equal(calls.collections[0].entries.size, 0, 'the closed file keeps no entry');
  }, { sleep: 0.3 });
});
