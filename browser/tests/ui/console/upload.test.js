// The console window's bare /upload (js/ui/console/modal.js): the browser's chooser hands back one file; a .stencil
// opens as a project, anything else opens here as a picture, the field is emptied for the next pick, and an open
// that fails prints its reason in the console instead of escaping as an unhandled rejection.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { until, flush } from '../../helpers/timers.js';

installMemoryStorage();
const read = [];
const doc = installDom({ autoCreateById: true }, {
  window: createStubElement('window', { getComputedStyle: () => ({}) }),
  getComputedStyle: () => ({ getPropertyValue: () => '' }),
  matchMedia: () => ({ matches: true }),
  requestAnimationFrame: () => 0, cancelAnimationFrame() {},
  FileReader: class { readAsDataURL(file) { read.push(file.name); } },
});
doc.getElementById('console-input').ownerDocument = { createElement: () => ({ getContext: () => null }), documentElement: null };
const { StencilConsoleModal } = await import('../../../js/ui/console/modal.js');

const opened = [];
const log = [];
const app = {
  export: { openProjectFile: async (file) => { opened.push(file.name); if (/broken/.test(file.name)) throw new Error('not a Stencil project'); } },
  storage: { incognito: false, save: () => log.push('saved'), newTemporary: () => log.push('new editor') },
  zoomPan: { syncViewportHeight() {} }, tabs: { reportActive() {} },
};
const overlay = createStubElement('stencil-console-modal', { $: (id) => doc.getElementById(id), querySelector: () => null });
StencilConsoleModal.prototype.wire.call(overlay, app);
const upload = doc.getElementById('console-upload');
const out = doc.getElementById('console-out');
const printed = () => out.children.map((c) => c.dataset.text).join('\n');

const pick = (file) => {
  upload.files = file ? [file] : [];
  upload.value = file ? `C:\\fakepath\\${file.name}` : '';
  upload.dispatch('change', {});
};

test('a .stencil opens as a project, whatever the case of its extension, and the field is emptied', async () => {
  pick({ name: 'trip.stencil', type: '' });
  assert.equal(upload.value, '', 'the same file can be picked again');
  pick({ name: 'PLAN.STENCIL', type: '' });
  await until(() => opened.length === 2, 'both projects opened');
  assert.deepEqual([opened, read, log], [['trip.stencil', 'PLAN.STENCIL'], [], []], 'neither read as a picture');
});

test('a picture opens here: the project in hand saved first, then a new editor reads the file', async () => {
  pick({ name: 'cat.png', type: 'image/png' });
  await until(() => read.length, 'the picture read');
  assert.deepEqual([read, log], [['cat.png'], ['saved', 'new editor']]);
});

test('a chooser closed with nothing picked opens nothing', async () => {
  const before = [opened.length, read.length];
  pick(null);
  await flush();
  assert.deepEqual([opened.length, read.length], before);
});

test('a project that fails to open prints why in the console', async () => {
  pick({ name: 'broken.stencil', type: '' });
  await until(() => /not a Stencil project/.test(printed()), 'the reason printed');
  assert.match(printed(), /error: not a Stencil project/);
});
