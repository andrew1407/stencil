// Finding the binary: the setting, then STENCIL_CLI, then PATH — and the PATH walk memoized,
// because an open-and-save burst asks for it twice in a row.
import test from 'node:test';
import assert from 'node:assert/strict';
import { chmodSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, relative } from 'node:path';

import { installVscodeStub, makeDocument, makeVscode } from '../../helpers/vscodeStub.js';

const withLib = async (options, body) => {
  const dir = mkdtempSync(join(tmpdir(), 'stencil-vsce-cli-'));
  const { vscode } = makeVscode(options);
  const host = installVscodeStub(vscode);
  try {
    return await body({
      dir, vscode,
      cliLocator: await host.import('lib/spawn/cliLocator.js'),
      pathSearch: await host.import('lib/pathSearch.js'),
    });
  } finally {
    host.restore();
    rmSync(dir, { recursive: true, force: true });
  }
};

const executable = (dir, name = 'stencil') => {
  const path = join(dir, name);
  writeFileSync(path, '#!/bin/sh\nexit 0\n');
  chmodSync(path, 0o755);
  return path;
};

const POSIX_ONLY = { skip: process.platform === 'win32' ? 'POSIX file modes' : false };

test('the chain is the setting, then STENCIL_CLI, then PATH', POSIX_ONLY, async () => {
  await withLib({}, ({ cliLocator, dir }) => {
    const configured = executable(dir, 'from-setting');
    const onPathDir = join(dir, 'bin');
    mkdirSync(onPathDir);
    const walked = executable(onPathDir);
    const env = { PATH: onPathDir, STENCIL_CLI: executable(dir, 'from-env') };
    assert.equal(cliLocator.locateCli({ configured, env }), configured);
    assert.equal(cliLocator.locateCli({ env }), env.STENCIL_CLI);
    assert.equal(cliLocator.locateCli({ env: { PATH: onPathDir } }), walked);
    assert.equal(cliLocator.locateCli({ env: { PATH: join(dir, 'nowhere') } }), null);
  });
});

test('a setting that names nothing executable is refused, not guessed at', POSIX_ONLY, async () => {
  await withLib({}, ({ cliLocator, dir }) => {
    const notExecutable = join(dir, 'plain.txt');
    writeFileSync(notExecutable, 'hello\n');
    assert.equal(cliLocator.locateCli({ configured: notExecutable, env: { PATH: '' } }), null);
    assert.equal(cliLocator.locateCli({ configured: dir, env: { PATH: '' } }), null, 'not a file');
  });
});

test('a relative setting or STENCIL_CLI is refused, never resolved against the workspace', POSIX_ONLY, async () => {
  await withLib({}, ({ cliLocator, dir }) => {
    executable(dir, 'rel-stencil');
    const onPathDir = join(dir, 'bin');
    mkdirSync(onPathDir);
    executable(onPathDir);
    const env = { PATH: onPathDir };
    assert.equal(cliLocator.resolveConfigured('rel-stencil'), null);
    assert.equal(cliLocator.locateCli({ configured: 'rel-stencil', env }), null, 'not skipped to PATH either');
    assert.equal(cliLocator.locateCli({ configured: './rel-stencil', env }), null);
    assert.equal(cliLocator.locateCli({ env: { ...env, STENCIL_CLI: 'rel-stencil' } }), null);
    const absolute = executable(dir, 'abs-stencil');
    assert.equal(cliLocator.locateCli({ configured: absolute, env: { ...env, STENCIL_CLI: 'rel' } }), absolute,
      'an absolute setting wins over a relative STENCIL_CLI');
  });
});

test('the refusal names itself; a plain miss says "not found"', async () => {
  await withLib({}, ({ cliLocator, vscode }) => {
    vscode.workspace.getConfiguration = () => ({ get: () => 'tools/stencil' });
    assert.equal(cliLocator.missingCliMessage(vscode, {}), cliLocator.RELATIVE_CLI_MESSAGE);
    assert.match(cliLocator.RELATIVE_CLI_MESSAGE, /must be absolute/);
    vscode.workspace.getConfiguration = () => ({ get: () => '' });
    assert.equal(cliLocator.missingCliMessage(vscode, { STENCIL_CLI: 'stencil' }), cliLocator.RELATIVE_CLI_MESSAGE);
    assert.equal(cliLocator.missingCliMessage(vscode, {}), cliLocator.MISSING_CLI_MESSAGE);
  });
});

test('the PATH walk is memoized per PATH, and a new PATH misses', POSIX_ONLY, async () => {
  await withLib({}, ({ dir, pathSearch }) => {
    const onPathDir = join(dir, 'bin');
    mkdirSync(onPathDir);
    const path = executable(onPathDir);
    assert.equal(pathSearch.onPath('stencil', { PATH: onPathDir }), path);

    rmSync(path);
    assert.equal(pathSearch.onPath('stencil', { PATH: onPathDir }), path, 'the memo answered');
    assert.equal(pathSearch.onPath('stencil', { PATH: `${onPathDir}:` }), null, 'a new key walks');
    pathSearch.forgetPathWalk();
    assert.equal(pathSearch.onPath('stencil', { PATH: onPathDir }), null, 'forgotten, walked');
  });
});

test('a name with a separator is a path, never a PATH lookup', POSIX_ONLY, async () => {
  await withLib({}, ({ dir, pathSearch }) => {
    const path = executable(dir);
    assert.equal(pathSearch.onPath(path, { PATH: dir }), path);
    assert.equal(pathSearch.onPath(join(dir, 'absent'), { PATH: dir }), null);
  });
});

test('a relative PATH entry is skipped, so `.` never runs a binary from the script folder', POSIX_ONLY, async () => {
  await withLib({}, ({ dir, pathSearch }) => {
    executable(dir);
    const rel = relative(process.cwd(), dir);
    assert.ok(rel && !rel.startsWith('/'));
    assert.equal(pathSearch.onPath('stencil', { PATH: rel }), null);
    assert.equal(pathSearch.onPath('stencil', { PATH: `${rel}:${dir}` }), join(dir, 'stencil'));
  });
});

test('cliFor reads the setting through the editor, per document', POSIX_ONLY, async () => {
  await withLib({}, ({ cliLocator, dir, vscode }) => {
    const configured = executable(dir);
    vscode.workspace.getConfiguration = () => ({ get: () => configured });
    assert.equal(cliLocator.cliFor(vscode, makeDocument()), configured);
  });
});

test('the executable-suffix table is frozen', async () => {
  await withLib({}, ({ pathSearch }) => {
    assert.ok(Object.isFrozen(pathSearch.EXE_SUFFIXES));
    assert.ok(pathSearch.EXE_SUFFIXES.includes(''), 'a bare name is always tried');
  });
});
