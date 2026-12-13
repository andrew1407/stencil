// The Project keywords window (js/ui/meta/keywordsModal.js over projectMetaModal.js): it opens on the stored
// keywords, Save writes the chips plus a word still typed in the field, and Cancel or a close discards. A project
// not yet saved, or a store that refuses the write, keeps the window open and says which.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../helpers/menuDom.js';

const doc = installMenuDom();
const notes = [];
globalThis.window = { addEventListener() {}, removeEventListener() {}, innerWidth: 1000, innerHeight: 800, matchMedia: () => ({ matches: true }) };
globalThis.matchMedia = () => ({ matches: true });
globalThis.getComputedStyle = () => ({ display: 'block' });
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { StencilKeywordsModal } = await import('../../../js/ui/meta/keywordsModal.js');
doc.body.innerHTML = `<div><button id="keywords-btn"></button>${StencilKeywordsModal.template()}<div id="notify-balloon"></div></div>`;
doc.getElementById('notify-balloon').notify = (m, kind) => notes.push([m, kind]);

const metas = { p1: { id: 'p1', keywords: ['cats', 'maps'] } };
const writes = [];
const app = {
  activeProjectId: 'p1', refuse: false,
  storage: { store: { getMeta: (id) => metas[id] ?? null } },
  projectTransfer: { setProjectKeywords: (id, v) => { writes.push([id, v]); return app.refuse ? null : { ...metas[id], keywords: v }; } },
};
new StencilKeywordsModal().wire(app);
const overlay = doc.getElementById('keywords-overlay');
const input = doc.getElementById('keywords-input');
const chips = () => doc.getElementById('keywords-chips').children.map((c) => c.textContent.trim());
const click = (id) => doc.getElementById(`keywords-${id}`).dispatch('click', { preventDefault() {}, stopPropagation() {} });
const isOpen = () => overlay.classList.contains('modal-open');
const open = () => { overlay.__stencilModal.open(); };
const reset = () => { if (isOpen()) overlay.__stencilModal.close(); writes.length = 0; notes.length = 0; app.refuse = false; app.activeProjectId = 'p1'; };

test('it opens on the stored keywords; Save writes the chips and the word still typed, then closes', () => {
  reset();
  open();
  assert.deepEqual(chips(), ['cats', 'maps']);
  input.value = 'harbour';
  click('add');
  input.value = 'old town';
  click('save');
  assert.deepEqual(writes, [['p1', ['old town', 'harbour', 'cats', 'maps']]]);
  assert.equal(isOpen(), false);
});

test('Cancel discards the added chips and the typed word: the next open shows what is stored', () => {
  reset();
  open();
  input.value = 'gone';
  click('add');
  input.value = 'typed';
  click('cancel');
  open();
  assert.deepEqual([chips(), input.value, writes], [['cats', 'maps'], '', []]);
});

test('Clear all then Save stores an empty list', () => {
  reset();
  open();
  click('clear');
  click('save');
  assert.deepEqual(writes, [['p1', []]]);
});

test('a project not yet saved writes nothing and says to save it first; the window stays open', () => {
  reset();
  app.activeProjectId = null;
  open();
  input.value = 'idea';
  click('save');
  assert.deepEqual([writes, notes, isOpen()], [[], [['Save the project first to add keywords', 'fail']], true]);
});

test('a store that refuses the write says so, and the window keeps what was typed', () => {
  reset();
  app.refuse = true;
  open();
  input.value = 'kept';
  click('save');
  assert.deepEqual([notes, isOpen(), input.value], [[['Could not save the keywords', 'fail']], true, 'kept']);
});
