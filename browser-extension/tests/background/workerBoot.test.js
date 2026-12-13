// background/background.js evaluated once under a chrome double that answers every API it lacks:
// what a worker start locks and listens to, and what its message listener lets through.
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../helpers/chromeStub.js';
import { MSG } from '../../src/lib/messages.js';

// Every call the real stub has no answer for is logged by its dotted path and resolves undefined.
const loose = (real, path, log) => new Proxy(function () {}, {
  get: (_, k) => {
    if (k === 'then') return undefined;
    if (typeof k === 'symbol') return real[k];
    if (k in real) return real[k] && typeof real[k] === 'object' ? loose(real[k], `${path}.${k}`, log) : real[k];
    return loose({}, `${path}.${k}`, log);
  },
  apply: (_, __, args) => { log.push([path, args]); return Promise.resolve(undefined); },
});

let stub, real, onMessage;
const log = [];
const called = (path) => log.filter(([p]) => p === path).map(([, args]) => args);

before(async () => {
  stub = installChromeStub();
  real = globalThis.chrome;
  globalThis.chrome = loose(real, 'chrome', log);
  const heard = [];
  real.runtime.onMessage = { addListener: (fn) => heard.push(fn) };
  const warn = console.warn;
  console.warn = () => {};   // no OffscreenCanvas here: the toolbar icon is not this test's subject
  try {
    await import('../../src/background/background.js');
    for (let i = 0; i < 5; i++) await new Promise((r) => setImmediate(r));
  } finally { console.warn = warn; }
  [onMessage] = heard;
});
after(() => { globalThis.chrome = real; stub.restore(); });

test('a worker start pins session, local and sync storage to trusted contexts', () => {
  const trusted = [{ accessLevel: 'TRUSTED_CONTEXTS' }];
  assert.deepEqual(stub.sessionAccess, trusted, 'the session key area');
  assert.deepEqual(called('chrome.storage.local.setAccessLevel'), [trusted]);
  assert.deepEqual(called('chrome.storage.sync.setAccessLevel'), [trusted]);
});

test('a worker start listens for installs, starts, menu clicks and messages', () => {
  for (const event of ['runtime.onInstalled', 'runtime.onStartup', 'contextMenus.onClicked'])
    assert.equal(called(`chrome.${event}.addListener`).length, 1, event);
  assert.equal(typeof onMessage, 'function');
});

test('the message listener answers no unknown type, no inherited name and no stranger', () => {
  const page = { id: 'stencil-ext', tab: { id: 3, url: 'https://a.example/' }, url: 'https://a.example/' };
  for (const type of ['stencil-nope', 'constructor', 'toString', '__proto__', undefined])
    assert.equal(onMessage({ type }, page, () => assert.fail('answered')), undefined, String(type));
  assert.equal(onMessage(null, page, () => assert.fail('answered')), undefined);
  // A store write is the extension's own pages' message: a web page's tab is refused before the handler.
  const before = JSON.stringify(stub.peek());
  assert.equal(onMessage({ type: MSG.STORE_WRITE, op: 'clearPins' }, page, () => assert.fail('answered')), undefined);
  assert.equal(JSON.stringify(stub.peek()), before);
});
