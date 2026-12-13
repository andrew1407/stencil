// The session commands (js/console/shell/handlersSession.js): the sync toggle, the assistant's
// settings — a key is set and forgotten but never printed — and the server project verbs.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createMemoryStorage, installMemoryStorage } from '../../helpers/memoryStorage.js';

const local = installMemoryStorage();
const tab = createMemoryStorage();
Object.defineProperty(globalThis, 'sessionStorage', { value: tab, configurable: true, writable: true });

const { createStencil, lastCall, called, withProjects } = await import('../../helpers/stencilApiRig.js');
const { createHandlers } = await import('../../../js/console/shell/handlers.js');
const { getSyncToServer } = await import('../../../js/core/remote/syncPref.js');
const { readSessionKey } = await import('../../../js/llm/sessionKey.js');

const KEY = 'sk-ant-test-0123456789abcdef';
const REMOTE = { id: 'r7', name: 'Gamma', serverUrl: 'http://s:8090' };
const printed = (out) => [].concat(out ?? []).join('\n');

const rig = () => {
  local.clear(); tab.clear();
  const app = withProjects();
  return { app, h: createHandlers({ app, stencil: createStencil(app) }) };
};
// The server verbs over a facade that lists one server project.
const remoteRig = (extra = {}) => {
  const app = withProjects();
  for (const name of ['openRemoteProject', 'openProjectInNewTab']) app[name] = (...a) => { app.calls.push([name, ...a]); };
  const stencil = { serverProjects: async () => [REMOTE], connections: [REMOTE.serverUrl], ...extra };
  return { app, stencil, h: createHandlers({ app, stencil }) };
};

test('sync prints the toggle, on / off set it for the next edit, and any other word throws', () => {
  const { h } = rig();
  assert.equal(h.sync(''), 'sync to server: on');
  assert.equal(h.sync('OFF'), 'sync to server: off');
  assert.equal(getSyncToServer(), false);
  assert.equal(h.sync(''), 'sync to server: off', 'asking changes nothing');
  assert.throws(() => h.sync('maybe'), /sync takes 'on' or 'off'/);
  assert.equal(getSyncToServer(), false, 'a refused word leaves it');
  assert.equal(h.sync('on'), 'sync to server: on');
  assert.equal(getSyncToServer(), true);
});

test('llm: no reply ever prints a key — set, asked for, listed or forgotten', () => {
  const { h } = rig();
  const out = [];
  out.push(h.llm('provider anthropic'), h.llm(`key ${KEY}`), h.llm('key'), h.llm(''), h.llm('provider'));
  assert.equal(readSessionKey()?.key, KEY, 'the key was taken');
  assert.equal(out[1], 'apiKey set');
  assert.equal(out[2], 'apiKey: (set)');
  out.push(h.llm('key forget'), h.llm('key'));
  assert.equal(readSessionKey(), null);
  assert.equal(out.at(-1), 'apiKey: (unset)');
  // A provider whose key the facade reads back in clear still prints only that one is set.
  out.push(h.llm('provider openai-compat'), h.llm(`key,${KEY}`), h.llm('key'), h.llm(''));
  assert.equal(out.at(-2), 'apiKey: (set)');
  assert.ok(!out.map(printed).join('\n').includes(KEY), 'no line carries the key');
  assert.ok(!out.map(printed).join('\n').includes(KEY.slice(0, 12)), 'nor a fragment of it');
});

test('llm: the other settings read back, an unset one says so, and an unknown word throws', () => {
  const { h } = rig();
  assert.equal(h.llm('model claude-haiku-4-5'), 'model set');
  assert.equal(h.llm('model'), 'model: claude-haiku-4-5');
  assert.equal(h.llm('URL http://localhost:11434'), 'baseUrl set');
  assert.deepEqual(h.llm('').map((l) => l.split(':')[0]), ['provider', 'baseUrl', 'model'], 'the list names no key row');
  assert.throws(() => h.llm('secret x'), /llm takes/);
});

test('fetch and open-tab find a server project by name in any casing, and say when none matches', async () => {
  const { app, h } = remoteRig();
  assert.equal(await h.fetch('gamma'), 'fetched Gamma from http://s:8090');
  assert.deepEqual(lastCall(app, 'openRemoteProject'), ['openRemoteProject', REMOTE]);
  await assert.rejects(() => h.fetch('gamma http://other'), /no server project called 'gamma'/);
  await assert.rejects(() => h.fetch(''), /fetch takes a server project's name/);
  assert.equal(called(app, 'openRemoteProject').length, 1);
  app.openRemoteProjectInNewTab = (m) => { app.calls.push(['openRemoteProjectInNewTab', m]); return true; };
  assert.equal(await h['open-tab']('GAMMA'), 'opened Gamma in a new tab');
  assert.deepEqual(lastCall(app, 'openRemoteProjectInNewTab')[1], { ...REMOTE, address: REMOTE.serverUrl, remoteId: 'r7' });
  assert.equal(await h['open-tab']('beta'), 'opened Beta in a new tab', 'a saved project wins');
  assert.deepEqual(lastCall(app, 'openProjectInNewTab'), ['openProjectInNewTab', 2]);
  await assert.rejects(() => h['open-tab']('zeta'), /no project called 'zeta'/);
});

test('disconnect, prompt, reveal-speed and exit reach the facade or the host', async () => {
  const dropped = [];
  const moved = [];
  const { app, h } = remoteRig({
    disconnect: (url) => dropped.push(url),
    prompt: async (text) => ({ reply: `did ${text}` }),
    settings: { consoleSpeed: 0.27 },
  });
  assert.deepEqual(h.disconnect('http://s:8090'), ['  http://s:8090']);
  h.disconnect('');
  assert.deepEqual(dropped, ['http://s:8090', undefined], 'no address drops them all');
  assert.equal(await h.prompt('rotate left'), 'did rotate left');
  await assert.rejects(() => h.prompt(''), /prompt needs text/);
  app.settings.setMotion = (...a) => moved.push(a);
  assert.equal(h['reveal-speed'](''), 'reveal speed is 0.27');
  assert.equal(h['reveal-speed']('0.5'), 'reveal speed 0.5');
  assert.match(h['reveal-speed']('off'), /appears instantly/);
  assert.match(h['reveal-speed']('7'), /^usage: \/reveal-speed/);
  assert.deepEqual(moved, [['consoleSpeed', 0.5], ['consoleSpeed', 1]], 'a value out of range sets nothing');
  let closed = 0;
  h.exit('', { close: () => { closed++; } });
  assert.equal(closed, 1);
});
