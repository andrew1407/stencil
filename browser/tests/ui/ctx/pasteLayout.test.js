// The context menu's Paste Layout row (js/ui/ctx/actions.js): it closes the menu, reads the clipboard's text and
// installs it only when it is a layout; an empty clipboard, text that is no JSON, JSON that is no layout and a
// refused clipboard each install nothing and say which it was.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { installDom, createStubElement } from '../../helpers/dom.js';

installMemoryStorage();
const doc = installDom({ autoCreateById: true }, { window: { addEventListener() {}, removeEventListener() {}, dispatchEvent: () => true } });
const toasts = [];
doc.getElementById('notify-balloon').notify = (msg, kind) => toasts.push([msg, kind]);
const { wireCtxActions } = await import('../../../js/ui/ctx/actions.js');

// Every row the wiring asks its menu for is a stub of its own; the test clicks the one it means.
const rows = new Map();
const menu = { querySelector: (sel) => { if (!rows.has(sel)) rows.set(sel, createStubElement('div')); return rows.get(sel); }, querySelectorAll: () => [] };
const log = [];
const app = { export: { applyPastedLayout: (data) => log.push(['installed', data]) } };
wireCtxActions(app, { menu, closeMenu: () => log.push(['menu shut']), wireSubmenu() {} });

const pasteWith = async (readText) => {
  toasts.length = 0;
  log.length = 0;
  Object.defineProperty(globalThis, 'navigator', { value: { clipboard: { readText } }, configurable: true });
  await rows.get('#ctx-paste-layout').dispatch('click', {});
  await new Promise((r) => setImmediate(r));
  return { log: [...log], toasts: [...toasts] };
};

test('a layout on the clipboard is installed as read, the menu shut first, nothing said', async () => {
  const layout = { lines: [{ points: [[1, 2], [3, 4]] }] };
  assert.deepEqual(await pasteWith(async () => JSON.stringify(layout)), { log: [['menu shut'], ['installed', layout]], toasts: [] });
});

test('each clipboard that holds no layout installs nothing and says why', async () => {
  const cases = [
    ['an empty clipboard', async () => '', 'Clipboard is empty'],
    ['text that is no JSON', async () => 'not { json', 'Clipboard does not contain a layout JSON'],
    ['JSON null', async () => 'null', 'Clipboard does not contain a layout JSON'],
    ['JSON without lines', async () => '{"points":[]}', 'Clipboard does not contain a layout JSON'],
    ['lines that are no list', async () => '{"lines":{"0":1}}', 'Clipboard does not contain a layout JSON'],
    ['a refused clipboard', async () => { throw new Error('Read permission denied'); }, 'Clipboard read failed: Read permission denied'],
  ];
  for (const [name, readText, said] of cases) {
    assert.deepEqual(await pasteWith(readText), { log: [['menu shut']], toasts: [[said, 'fail']] }, name);
  }
});
