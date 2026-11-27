// Stencil: About — the about block every Stencil app shows, from config/about.json and the
// extension's own package.json version, and its button opening the repository.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

import { installVscodeStub, makeVscode } from './helpers/vscodeStub.js';

const ABOUT = JSON.parse(readFileSync(new URL('../../common/config/about.json', import.meta.url), 'utf8'));
const PKG = JSON.parse(readFileSync(new URL('../package.json', import.meta.url), 'utf8'));

const withAbout = async (answer, body) => {
  const { vscode, calls } = makeVscode({});
  vscode.window.showInformationMessage = (message, ...items) => { calls.infos.push({ message, items }); return Promise.resolve(answer); };
  const host = installVscodeStub(vscode);
  try { return await body({ calls, about: await host.import('about.js') }); } finally { host.restore(); }
};

test('About names the extension\'s version, the ecosystem and the repository', async () => {
  await withAbout(undefined, async ({ calls, about }) => {
    about.register({ subscriptions: [], extension: { packageJSON: PKG } });
    assert.ok(calls.commands.has('stencil.about'), 'registered under the id package.json declares');
    assert.equal(about.aboutText(PKG.version), `Stencil for VS Code v${PKG.version} · ${ABOUT.ecosystem} · ${ABOUT.repository}`);
    await about.showAbout(PKG.version);
    assert.deepEqual(calls.infos.at(-1), { message: about.aboutText(PKG.version), items: ['Open on GitHub'] });
    assert.deepEqual(calls.opened, [], 'dismissed: nothing opens');
  });
});

test('with no version known it names none, never a bare "v"', async () => {
  await withAbout(undefined, async ({ about }) => {
    assert.equal(about.aboutText(''), `Stencil for VS Code · ${ABOUT.ecosystem} · ${ABOUT.repository}`);
  });
});

test('its button opens the repository in the browser', async () => {
  await withAbout('Open on GitHub', async ({ calls, about }) => {
    await about.showAbout(PKG.version);
    assert.deepEqual(calls.opened, [ABOUT.repository]);
  });
});
