// A project row's inline rename (js/ui/projects/row/rename.js): ✓ is offered for a changed name the store accepts,
// Enter or ✓ renames, Escape or a click away discards, and nothing inside the editor reaches the row's own click.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.matchMedia = () => ({ matches: true });
const { setMotionPrefs } = await import('../../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { beginRowRename } = await import('../../../../js/ui/projects/row/rename.js');

const TAKEN = 'Beta';
const rename = ({ accepts = true } = {}) => {
  const row = doc.createElement('div');
  const name = doc.createElement('span');
  row.appendChild(name);
  doc.body.appendChild(row);
  const meta = { id: 'a', name: 'Alpha' };
  const seen = { renamed: [], renders: 0, cancelled: 0, rowClicks: 0 };
  const app = {
    storage: { store: { validateName: (v, exceptId) => (v === TAKEN && exceptId === 'a'
      ? { ok: false, reason: `"${TAKEN}" is taken` } : { ok: true, reason: '' }) } },
    projectTransfer: { renameProject: (id, next) => { seen.renamed.push([id, next]); return accepts; } },
  };
  beginRowRename({ meta, name, app, render: () => { seen.renders += 1; }, gesture: { cancel: () => { seen.cancelled += 1; } } });
  const [wrap] = row.children;
  const [input, accept, cancel] = wrap.children;
  const type = (text) => { input.value = text; input.dispatch('input'); };
  const key = (k) => input.dispatch('keydown', { key: k });
  return { row, wrap, input, accept, cancel, meta, seen, type, key };
};

test('the editor takes the name\'s place holding it, and ✓ waits for a change', () => {
  const r = rename();
  assert.equal(r.wrap.className, 'project-rename-wrap');
  assert.equal(r.input.value, 'Alpha');
  assert.equal(doc.activeElement, r.input, 'the caret is in the field');
  assert.equal(r.seen.cancelled, 1, 'the row\'s armed open gesture is called off');
  assert.deepEqual([r.accept.disabled, r.accept.dataset.title], [true, 'No change']);
  r.key('Enter');
  assert.deepEqual([r.seen.renamed, r.seen.renders], [[], 0], 'Enter on an unchanged name does nothing');
});

test('Enter renames to the trimmed text, once, and the list is drawn again', () => {
  const r = rename();
  r.type('  Gamma ');
  assert.deepEqual([r.accept.disabled, r.accept.dataset.title], [false, 'Save name (Enter)']);
  r.key('Enter');
  r.key('Enter');
  r.input.dispatch('blur');
  assert.deepEqual(r.seen.renamed, [['a', 'Gamma']]);
  assert.equal(r.meta.name, 'Gamma');
  assert.equal(r.seen.renders, 1, 'the blur that follows the re-render is not a second finish');
});

test('a name the store refuses disables ✓ with the reason, and neither Enter nor ✓ renames', () => {
  const r = rename();
  r.type(TAKEN);
  assert.deepEqual([r.accept.disabled, r.accept.dataset.title], [true, `"${TAKEN}" is taken`]);
  r.key('Enter');
  r.accept.dispatch('click');
  assert.deepEqual([r.seen.renamed, r.seen.renders, r.meta.name], [[], 0, 'Alpha']);
});

test('a rename the store turns down at the last moment leaves the row its old name', () => {
  const r = rename({ accepts: false });
  r.type('Gamma');
  r.accept.dispatch('click');
  assert.deepEqual(r.seen.renamed, [['a', 'Gamma']]);
  assert.equal(r.meta.name, 'Alpha');
  assert.equal(r.seen.renders, 1);
});

for (const [how, leave] of [['Escape', (r) => r.key('Escape')], ['✗', (r) => r.cancel.dispatch('click')], ['a click away', (r) => r.input.dispatch('blur')]]) {
  test(`${how} discards what was typed`, () => {
    const r = rename();
    r.type('Gamma');
    leave(r);
    assert.deepEqual([r.seen.renamed, r.meta.name, r.seen.renders], [[], 'Alpha', 1]);
  });
}

test('a press, click or double click inside the editor never reaches the row, and its keys stay in the field', () => {
  const r = rename();
  for (const type of ['mousedown', 'click', 'dblclick']) {
    let stopped = 0;
    r.wrap.dispatch(type, { stopPropagation() { stopped += 1; } });
    assert.equal(stopped, 1, type);
  }
  let stopped = 0;
  r.input.dispatch('keydown', { key: 'p', stopPropagation() { stopped += 1; } });
  assert.equal(stopped, 1, 'a window hotkey is not fired by typing a name');
});

test('Enter or Escape that belongs to an IME composition neither renames nor closes the row\'s editor', () => {
  const r = rename();
  r.type('ガンマ');
  r.input.dispatch('keydown', { key: 'Enter', isComposing: true });
  r.input.dispatch('keydown', { key: 'Escape', isComposing: true });
  assert.deepEqual([r.seen.renamed, r.seen.renders, r.input.value], [[], 0, 'ガンマ']);
  r.key('Enter');
  assert.deepEqual(r.seen.renamed, [['a', 'ガンマ']]);
});
