// The doors past the greyed controls (pair contract §6b): for a viewer guest on its host's project the
// context menu's filter and tint, a pasted layout, and a pasted or dropped picture change nothing and say
// the gate's reason; an editor guest and a viewer on its own local project go through as before.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { until, flush } from '../../helpers/timers.js';

const toasts = [];
const radios = ['none', 'bw', 'sepia'].map((value) => createStubElement('input', { value, checked: value === 'none' }));
const doc = installDom({
  autoCreateById: true,
  querySelectorAll: (sel) => (sel === 'input[name="ctxFilter"]' ? radios : []),
}, { window: { innerWidth: 1000, innerHeight: 800, addEventListener() {}, removeEventListener() {} } });
doc.register('notify-balloon', createStubElement('div', { notify: (msg) => toasts.push(msg) }));

const { VIEW_ONLY } = await import('../../../js/core/app/viewerLock.js');
const { wireCtxStyleActions } = await import('../../../js/ui/ctx/styleActions.js');
const { wireCtxActions } = await import('../../../js/ui/ctx/actions.js');
const { wireDropPaste } = await import('../../../js/ui/bindings/dropPaste.js');
const { SettingsController } = await import('../../../js/core/settings/controller.js');
const { applyPastedLayout } = await import('../../../js/core/layoutInstall.js');

const HOST = 'https://abcd1234.pair.invalid';
const LAYOUT = { imageWidth: 200, imageHeight: 100, lines: [{ points: [{ x: 1, y: 2 }, { x: 3, y: 4 }] }] };

// The editor a door reaches: the real settings and layout install, the image paths recorded.
const editor = (access, link = { address: HOST, remoteId: 'r1', version: 1 }, answer = null) => {
  const app = {
    opened: [], asked: [], sync: 0, saves: 0,
    remoteLink: link, image: {}, canvas: { width: 200, height: 100 }, lines: [], currentLine: null,
    imageFilter: 'none', filterColor: '#7c3aed', filterDirty: false, allowFormulas: false, formulaX: '', formulaY: '',
    renderer: { redraw() {} }, coordTable: { update() {} }, storage: { saveSoon() {}, save() {}, incognito: false },
    remoteSync: { scheduleRemoteSync() { app.sync++; } }, history: { historyStep: -1, history: [], floor: [] },
    formula: { validateCtx: () => true }, tooltip: { hide() {} }, hideSelectionPanels() {},
    saveHistory() { app.saves++; },
    askAlt: async (msg) => { app.asked.push(msg); return answer; },
    confirm: async (msg) => { app.asked.push(msg); return false; },
    openImageNewTab: (f) => app.opened.push(f.name),
  };
  app.pairing = { access, state: { role: 'guest', status: 'joined', address: HOST, peerName: 'Studio' },
    viewing: (l) => app.pairing.access === 'view' && !!l?.address && l.address === HOST };
  app.settings = new SettingsController(app);
  app.export = { applyPastedLayout: (data, from) => applyPastedLayout(app, data, from) };
  return app;
};

// The menu holds every ctx-* row: a scoped `#id` lookup answers from the stub document.
const ctxMenu = () => createStubElement('div', { querySelector: (sel) => doc.getElementById(sel.slice(1)) });

// Fresh listeners per case: the stub document and its elements keep every one they are given.
const wired = (app) => {
  for (const el of [doc, ...doc.els.values(), ...radios]) for (const k of Object.keys(el.listeners)) delete el.listeners[k];
  toasts.length = 0;
  wireCtxStyleActions(app, { menu: ctxMenu(), closeMenu() {} });
  wireDropPaste(app);
};
const pickRadio = (value) => { for (const r of radios) r.checked = r.value === value; radios.find((r) => r.value === value).dispatch('change'); };
const picture = { name: 'cat.png', type: 'image/png' };
const dropPicture = () => doc.dispatch('drop', { preventDefault() {}, clientX: 100, clientY: 100,
  dataTransfer: { types: ['Files'], files: [picture], getData: () => '' } });
const paste = (clipboardData) => doc.dispatch('paste', { preventDefault() {}, target: createStubElement('div'), clipboardData });
const pastePicture = () => paste({ items: [{ kind: 'file', type: 'image/png', getAsFile: () => picture }], files: [picture], getData: () => '' });
const pasteLayout = () => paste({ items: [{ kind: 'string', type: 'text/plain' }], files: [], getData: () => JSON.stringify(LAYOUT) });

test('a viewer on its host\'s project: the context menu\'s filter and tint change nothing and say why', () => {
  const app = editor('view');
  wired(app);
  pickRadio('bw');
  assert.equal(app.imageFilter, 'none');
  assert.equal(app.sync, 0);
  assert.deepEqual(toasts, [VIEW_ONLY]);
  const tint = doc.getElementById('ctx-tint-color');
  tint.value = '#00ff00';
  tint.dispatch('input');
  assert.equal(app.filterColor, '#7c3aed');
  assert.equal(tint.value, '#7c3aed', 'the well snaps back');
  tint.value = '#00ff00';
  tint.dispatch('change');
  assert.equal(app.filterColor, '#7c3aed');
  const formulas = doc.getElementById('ctx-allow-formulas');
  formulas.checked = true;
  formulas.dispatch('change');
  assert.equal(app.allowFormulas, false);
  assert.equal(formulas.checked, false);
  assert.ok(toasts.every((t) => t === VIEW_ONLY));
});

test('a viewer on its host\'s project: a pasted layout, a pasted picture and a dropped picture change nothing and say why', async () => {
  for (const [name, door] of [['a pasted layout', pasteLayout], ['a pasted picture', pastePicture], ['a dropped picture', dropPicture]]) {
    const app = editor('view', undefined, 'confirm');
    wired(app);
    door();
    await until(() => toasts.length, `${name} refused`);   // the door's last word: nothing reaches the editor after it
    await flush();
    assert.deepEqual(toasts, [VIEW_ONLY], name);
    assert.deepEqual([app.lines, app.saves, app.opened], [[], 0, []], `${name} reached the editor`);
  }
});

test('a viewer\'s picture dropped into a new page goes there: only the host\'s own page refuses it', async () => {
  const app = editor('view', undefined, 'alt');
  wired(app);
  dropPicture();
  await until(() => app.opened.length, 'the picture opened in a new page');
  await flush();
  assert.deepEqual(app.opened, ['cat.png']);
  assert.deepEqual(toasts, []);
});

test('the context menu\'s Upload layout and Paste image never open for a viewer', async () => {
  const app = editor('view');
  wired(app);
  let picked = 0;
  doc.getElementById('upload-json').click = () => { picked++; };
  const reads = [];
  const saved = Object.getOwnPropertyDescriptor(globalThis, 'navigator');
  Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { clipboard: { read: async () => { reads.push(1); return []; } } } });
  try {
    wireCtxActions(app, { menu: ctxMenu(), closeMenu() {}, wireSubmenu() {} });
    doc.getElementById('ctx-ul-layout').dispatch('click');
    doc.getElementById('ctx-paste-img').dispatch('click');
    await until(() => toasts.length === 2, 'both rows refused');
    await flush();
    assert.deepEqual([picked, reads.length], [0, 0]);
    assert.deepEqual(toasts, [VIEW_ONLY, VIEW_ONLY]);
    app.pairing.access = 'edit';
    doc.getElementById('ctx-ul-layout').dispatch('click');
    assert.equal(picked, 1, 'an editor picks a file');
  } finally {
    if (saved) Object.defineProperty(globalThis, 'navigator', saved); else delete globalThis.navigator;
  }
});

// Each door through to the editor: the filter set and sent, the layout installed, the picture asked about.
const goesThrough = async (app) => {
  wired(app);
  pickRadio('bw');
  assert.equal(app.imageFilter, 'bw');
  pasteLayout();
  await until(() => app.lines.length, 'the layout installed');
  assert.deepEqual(app.lines.map((l) => l.points.length), [2]);
  dropPicture();
  await until(() => app.asked.length === 1, 'the drop asked');
  assert.equal(app.asked.length, 1, 'the drop asks where the picture opens');
  pastePicture();
  await until(() => app.asked.length === 2, 'the paste asked');
  await flush();
  assert.equal(app.asked.length, 2, 'and the paste where it goes');
  assert.ok(!toasts.includes(VIEW_ONLY));
};

test('an editor guest goes through every door', () => goesThrough(editor('edit')));
test('a viewer whose editor shows its own local project goes through every door', () => goesThrough(editor('view', null)));
test('a viewer the host made an editor goes through them again', async () => {
  const app = editor('view');
  wired(app);
  pickRadio('bw');
  assert.equal(app.imageFilter, 'none');
  app.pairing.access = 'edit';
  await goesThrough(app);
});
