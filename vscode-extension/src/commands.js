// The terminal commands: the three `.stc` CLI invocations, emitting the script for another
// surface, and running an emitted `.pystc` on its interpreter. Each runs in the reused
// `Stencil` terminal with the script's own directory as the working directory, so a relative
// @source resolves the way it does on the command line.
import { existsSync } from 'node:fs';
import { basename } from 'node:path';
import * as vscode from 'vscode';

import { COMMANDS, LANGUAGE_ID } from './lib/ids.js';
import { cliFor, missingCliMessage } from './lib/spawn/cliLocator.js';
import { MISSING_PYTHON_MESSAGE, pythonFor } from './lib/spawn/pythonLocator.js';
import { emitTarget, pickEmitTarget } from './lib/emit/targets.js';
import { isPySource } from './lib/emit/pySource.js';
import { activeIn, spawn } from './lib/spawn/scriptSpawn.js';

const spawnCli = (buildArgs) => spawn(vscode, {
  document: activeIn(vscode, (document) => document.languageId === LANGUAGE_ID),
  missing: 'Open a .stc script first',
  locate: (document) => cliFor(vscode, document),
  missingBinary: missingCliMessage(vscode),
  buildArgs,
});

const pickImage = async () => {
  const picked = await vscode.window.showOpenDialog({
    canSelectMany: false, openLabel: 'Run script on', title: 'Stencil: image to run the script on',
  });
  return picked && picked.length ? picked[0].fsPath : null;
};

const runScript = () => spawnCli((path) => ['--script', path]);
const checkScript = () => spawnCli((path) => ['--script-check', path]);
const runScriptOnImage = () => spawnCli(async (path) => {
  const image = await pickImage();
  return image ? ['-i', image, '--script', path] : null;
});
const OVERWRITE = 'Overwrite';
// --no-clobber still refuses a file that appears between this check and the run.
const emitScript = () => spawnCli(async (path) => {
  const extension = await pickEmitTarget(vscode);
  if (!extension) return null;
  const out = emitTarget(path, extension);
  if (!existsSync(out)) return ['--no-clobber', '--script', path, '--script-emit', out];
  const choice = await vscode.window.showWarningMessage(
    `${basename(out)} already exists — overwrite it?`, { modal: true }, OVERWRITE);
  return choice === OVERWRITE ? ['--script', path, '--script-emit', out] : null;
});

const runPythonScript = () => spawn(vscode, {
  document: activeIn(vscode, isPySource),
  missing: 'Open a .pystc script first',
  locate: (document) => pythonFor(vscode, document),
  missingBinary: MISSING_PYTHON_MESSAGE,
  buildArgs: (path) => [path],
});

const HANDLERS = Object.freeze({
  [COMMANDS.runScript]: runScript,
  [COMMANDS.checkScript]: checkScript,
  [COMMANDS.runScriptOnImage]: runScriptOnImage,
  [COMMANDS.emitScript]: emitScript,
  [COMMANDS.runPythonScript]: runPythonScript,
});

const register = (context) => {
  for (const [id, handler] of Object.entries(HANDLERS)) {
    context.subscriptions.push(vscode.commands.registerCommand(id, handler));
  }
  return HANDLERS;
};

export { HANDLERS, checkScript, emitScript, register, runPythonScript, runScript,
  runScriptOnImage };
