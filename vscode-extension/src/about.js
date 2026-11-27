// Stencil: About — the about block every Stencil app shows: this extension's version, the DichES
// ecosystem and the source repository (config/about.json, a copy of common/config/about.json),
// with a button that opens the repository. Twin of the browser app's ui/about/footer.js.
import * as vscode from 'vscode';

import ABOUT from './config/about.json' with { type: 'json' };
import { COMMANDS } from './lib/ids.js';

const OPEN = 'Open on GitHub';

const aboutText = (version) => `Stencil for VS Code${version ? ` v${version}` : ''} · ${ABOUT.ecosystem} · ${ABOUT.repository}`;

const showAbout = async (version) => {
  const choice = await vscode.window.showInformationMessage(aboutText(version), OPEN);
  if (choice === OPEN) await vscode.env.openExternal(vscode.Uri.parse(ABOUT.repository));
  return choice;
};

const register = (context) => {
  const version = context.extension?.packageJSON?.version ?? '';
  context.subscriptions.push(vscode.commands.registerCommand(COMMANDS.about, () => showAbout(version)));
};

export { aboutText, register, showAbout };
