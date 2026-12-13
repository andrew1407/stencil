// The Open In window (js/ui/modal/openInModal.js): a server project is handed off as a reference, a local or paired
// one inline; a pairing's address is never offered to the bot; an image too large for a link is refused, saying why.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const notes = [];
const tabs = [];
const links = [];
// The operator's config, as the window would fetch it: a stand-in, so the bot's button has a username to show for.
globalThis.fetch = async () => ({ ok: true, json: async () => ({ desktopScheme: 'stencil', telegramBotUsername: 'stencil_bot' }) });
const doc = installDom({ autoCreateById: true }, {
  window: { matchMedia: () => ({ matches: true }), innerWidth: 1000, innerHeight: 800, addEventListener() {}, removeEventListener() {},
    open: (...args) => tabs.push(args) },
  matchMedia: () => ({ matches: true }),
});
doc.createElement = (tag) => createStubElement(tag, { click() { links.push(this.href); } });
doc.body = createStubElement('body');
const box = createStubElement('div', { getBoundingClientRect: () => ({ left: 0, top: 0, width: 200, height: 100, right: 200, bottom: 100 }) });
const overlay = doc.register('open-in-modal-overlay', createStubElement('div', { querySelector: (sel) => (sel === '.app-modal' ? box : null) }));
doc.register('notify-balloon', createStubElement('div', { notify: (m, kind) => notes.push([m, kind]) }));
const $ = (id) => doc.getElementById(id);

const { StencilOpenInModal } = await import('../../../js/ui/modal/openInModal.js');
const { pairAddress } = await import('../../../js/core/connection/urlRules.js');
const { INLINE_MAX_CHARS, INLINE_WARN_CHARS } = await import('../../../js/core/launch/desktopLink.js');

const SERVER = { address: 'https://srv.example', remoteId: 'p1', version: 3 };
const metas = new Map([['row', { id: 'row', name: 'Saved', remoteId: 'p9', address: 'https://srv.example' }], ['plain', { id: 'plain', name: '' }]]);
const app = {
  remoteLink: null, activeProjectId: 'live', imageDataUrl: 'data:image/png;base64,AAAA', imageBaseName: 'pic', imageExt: 'png',
  imageSource: null, imageResource: null, lines: [], unit: 'cm', pageSize: 'A4', canvas: { width: 10, height: 10 },
  storage: { incognito: false, imageReady: Promise.resolve(), store: { getMeta: (id) => metas.get(id) ?? null, get: () => null,
    resolveImage: async (_id, url) => url } },
};
const modal = new StencilOpenInModal();
const shell = modal.wire(app);
await new Promise((r) => setImmediate(r));   // the config promise lands
const reset = (over = {}) => {
  notes.length = 0; tabs.length = 0; links.length = 0;
  Object.assign(app, { remoteLink: null }, over);
  app.storage.incognito = !!over.incognito;
  if (overlay.classList.contains('modal-open')) shell.close();
};
const visible = (id) => $(id).style.display !== 'none';

// [the session, the status line, whether the bot is offered, the incognito box]
const SESSIONS = [
  ['a server project', { remoteLink: SERVER }, 'Server project on https://srv.example', true, false],
  ['a local project', {}, 'Local project (image + layout sent inline)', false, false],
  ['an incognito session', { incognito: true }, 'Incognito session (image + layout sent inline)', false, true],
  ['a paired host\'s project', { remoteLink: { address: pairAddress('0123456789abcdef'), remoteId: 'p1' } }, 'Local project (image + layout sent inline)', false, false],
];
for (const [name, session, status, bot, incog] of SESSIONS) {
  test(`${name}: "${status}", the bot ${bot ? 'offered' : 'not offered'}`, () => {
    reset(session);
    shell.open();
    assert.equal($('open-in-status').textContent, status);
    assert.deepEqual([visible('open-in-telegram'), visible('open-in-desktop'), $('open-in-incognito').checked], [bot, true, incog]);
  });
}

test('a saved row is named, never takes the session\'s incognito, and goes back to the session once closed', () => {
  reset({ incognito: true });
  modal.openFor('plain');
  assert.equal($('open-in-status').textContent, '"Untitled" (image + layout sent inline)');
  assert.equal($('open-in-incognito').checked, false);
  shell.close();
  modal.openFor('row');
  assert.deepEqual([$('open-in-status').textContent, visible('open-in-telegram')], ['Server project on https://srv.example', true]);
  $('open-in-cancel').dispatch('click');
  shell.open();
  assert.equal($('open-in-status').textContent, 'Incognito session (image + layout sent inline)', 'the row is forgotten');
});

test('the bot gets a start link for a short server reference, and the two commands to paste for a long one', () => {
  reset({ remoteLink: SERVER });
  shell.open();
  $('open-in-telegram').dispatch('click');
  assert.equal(tabs.length, 1);
  assert.match(tabs[0][0], /^https:\/\/t\.me\/stencil_bot\?start=1[\w-]{1,63}$/);
  assert.deepEqual(tabs[0].slice(1), ['_blank', 'noopener']);
  assert.ok(!overlay.classList.contains('modal-open'));
  const long = { address: `https://${'a'.repeat(60)}.example`, remoteId: 'p1' };
  reset({ remoteLink: long });
  shell.open();
  $('open-in-telegram').dispatch('click');
  assert.deepEqual(tabs, [['https://t.me/stencil_bot', '_blank', 'noopener']]);
  assert.equal($('open-in-fallback-cmds').textContent, `/connect ${long.address}\n/fetch p1`);
  assert.ok(visible('open-in-fallback-row') && overlay.classList.contains('modal-open'), 'the window stays for the copy');
  shell.close();
  shell.open();
  assert.ok(!visible('open-in-fallback-row'), 'a fresh open starts clean');
});

test('the desktop link carries a server reference with no image, and the incognito tick when set', async () => {
  reset({ remoteLink: SERVER });
  shell.open();
  $('open-in-incognito').checked = true;
  await $('open-in-desktop').listeners.click[0]();
  assert.equal(links.length, 1);
  assert.deepEqual(links, ['stencil://open?server=https%3A%2F%2Fsrv.example&id=p1&version=3&incognito=1'], 'a reference: no bytes, no token');
  assert.ok(!overlay.classList.contains('modal-open'));
});

test('a paired project goes inline, an image too large for a link is refused, and an unreadable row is said so', async () => {
  reset({ remoteLink: { address: pairAddress('0123456789abcdef'), remoteId: 'p1' } });
  shell.open();
  await $('open-in-desktop').listeners.click[0]();
  assert.ok(links[0].length > 0 && !links[0].includes('pair.invalid') && !links[0].includes('0123456789abcdef'), 'the pairing\'s address stays here');
  reset({ imageDataUrl: `data:image/png;base64,${'A'.repeat(INLINE_WARN_CHARS)}` });
  shell.open();
  await $('open-in-desktop').listeners.click[0]();
  assert.deepEqual([links.length, notes.map(([, kind]) => kind)], [1, ['info']], 'a large one goes with a warning');
  reset({ imageDataUrl: `data:image/png;base64,${'A'.repeat(INLINE_MAX_CHARS)}` });
  shell.open();
  await $('open-in-desktop').listeners.click[0]();
  assert.deepEqual(links, []);
  assert.deepEqual(notes.map(([, kind]) => kind), ['fail']);
  assert.match(notes[0][0], /^Image too large to hand off inline/);
  assert.ok(overlay.classList.contains('modal-open'), 'refused: the window stays');
  reset({ imageDataUrl: 'data:image/png;base64,AAAA' });
  modal.openFor('plain');
  await $('open-in-desktop').listeners.click[0]();
  assert.deepEqual([links, notes], [[], [['That project could not be read from storage', 'fail']]]);
});
