// The commands' test host: the stub editor with a fake CLI configured, and a saved script
// opened in it, under a temp folder removed afterwards.
import { chmodSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

import { installVscodeStub, makeDocument, makeVscode } from './vscodeStub.js';

export const fakeCli = (dir) => {
  const cli = join(dir, 'stencil');
  writeFileSync(cli, '#!/bin/sh\nexit 0\n');
  chmodSync(cli, 0o755);
  return cli;
};

export const withHost = async (options, body) => {
  const dir = mkdtempSync(join(tmpdir(), 'stencil-vsce-'));
  const { vscode, calls } = makeVscode({
    ...options, settings: { 'stencil.cliPath': fakeCli(dir), ...(options.settings ?? {}) },
  });
  const host = installVscodeStub(vscode);
  try {
    return await body({ calls, dir, host, vscode, commands: await host.import('commands.js') });
  } finally {
    host.restore();
    rmSync(dir, { recursive: true, force: true });
  }
};

export const openScript = (vscode, dir, name = 'demo.stc') => {
  const path = join(dir, name);
  writeFileSync(path, '@source a.png:\n');
  const document = makeDocument({ path });
  vscode.window.activeTextEditor = { document };
  return path;
};
