// The toolbar's project name (js/ui/bindings/controls/projectNameField.js): the pencil or a double click opens the
// rename on a saved project only, Enter or ✓ renames, Escape, ✗ or a click away puts the stored name back.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.window = { addEventListener() {}, removeEventListener() {} };
globalThis.matchMedia = () => ({ matches: true });
const { setMotionPrefs } = await import('../../../../js/ui/motion/motionPrefs.js');
setMotionPrefs({ mode: 'none' });
const { wireProjectNameField } = await import('../../../../js/ui/bindings/controls/projectNameField.js');
const { updateProjectTitle } = await import('../../../../js/ui/projects/window/projectTitle.js');

const mount = ({ incognito = false, activeProjectId = 'a', taken = 'Beta' } = {}) => {
  doc.body.innerHTML = `<div class="project-name-field"><input id="project-name-input">
    <button id="project-name-edit"></button><button id="project-color-btn"></button><button id="project-name-copy-btn"></button>
    <button id="project-name-accept" style="display:none"></button><button id="project-name-cancel" style="display:none"></button></div>`;
  const metas = new Map([['a', { id: 'a', name: 'Alpha' }]]);
  const renamed = [];
  const app = {
    activeProjectId, image: {}, imageBaseName: 'pic', nameEditing: false, launchQuery: null,
    storage: { incognito, store: { getMeta: (id) => metas.get(id) ?? null,
      validateName: (v) => (v === taken ? { ok: false, reason: `"${taken}" is taken` } : { ok: true, reason: '' }) } },
    projectTransfer: { renameProject: (id, v) => { renamed.push([id, v]); metas.get(id).name = v; return true; } },
  };
  const $ = (id) => doc.getElementById(id);
  wireProjectNameField(app);
  updateProjectTitle(app, true);
  const input = $('project-name-input');
  const type = (text) => { input.value = text; input.dispatch('input'); };
  const key = (k) => input.dispatch('keydown', { key: k });
  const shown = (id) => $(id).style.display !== 'none';
  return { app, $, input, renamed, type, key, shown };
};

test('the pencil opens the rename: the field unlocks, ✓ and ✗ take the place of the pencil, colour and copy', () => {
  const r = mount();
  assert.deepEqual([r.input.value, r.input.readOnly, r.shown('project-name-accept')], ['Alpha', true, false]);
  r.$('project-name-edit').click();
  assert.deepEqual([r.app.nameEditing, r.input.readOnly, doc.activeElement === r.input], [true, false, true]);
  assert.deepEqual(['accept', 'cancel', 'edit'].map((k) => r.shown(`project-name-${k}`)), [true, true, false]);
  assert.deepEqual([r.shown('project-color-btn'), r.shown('project-name-copy-btn')], [false, false]);
  assert.deepEqual([r.$('project-name-accept').disabled, r.$('project-name-accept').dataset.title], [true, 'No change']);
});

test('Enter renames to the trimmed text and leaves edit mode with the new name shown', () => {
  const r = mount();
  r.input.dispatch('dblclick');
  r.type('  Gamma ');
  r.key('Enter');
  assert.deepEqual(r.renamed, [['a', 'Gamma']]);
  assert.deepEqual([r.app.nameEditing, r.input.readOnly, r.input.value], [false, true, 'Gamma']);
  assert.deepEqual(['accept', 'cancel', 'edit'].map((k) => r.shown(`project-name-${k}`)), [false, false, true]);
});

test('a taken name greys ✓ with the reason and Enter renames nothing', () => {
  const r = mount();
  r.$('project-name-edit').click();
  r.type('Beta');
  assert.deepEqual([r.$('project-name-accept').disabled, r.$('project-name-accept').dataset.title], [true, '"Beta" is taken']);
  r.key('Enter');
  r.$('project-name-accept').click();
  assert.deepEqual([r.renamed, r.app.nameEditing], [[], true], 'still editing: the name can be put right');
});

for (const [how, leave] of [['Escape', (r) => r.key('Escape')], ['✗', (r) => r.$('project-name-cancel').click()], ['a click away', (r) => r.input.dispatch('blur')]]) {
  test(`${how} puts the stored name back and renames nothing`, () => {
    const r = mount();
    r.$('project-name-edit').click();
    r.type('Gamma');
    leave(r);
    assert.deepEqual([r.renamed, r.input.value, r.app.nameEditing, r.input.readOnly], [[], 'Alpha', false, true]);
    assert.ok(!r.shown('project-name-accept') && r.shown('project-name-edit'));
  });
}

// [the session, the name it shows]
const LOCKED = [
  ['an incognito session', { incognito: true }, 'Incognito'],
  ['a picture not yet saved', { activeProjectId: null }, 'pic'],
];
for (const [name, session, title] of LOCKED) {
  test(`${name} cannot be renamed: neither the pencil nor a double click opens the editor`, () => {
    const r = mount(session);
    assert.deepEqual([r.input.value, r.shown('project-name-edit')], [title, false]);
    r.$('project-name-edit').click();
    r.input.dispatch('dblclick');
    assert.deepEqual([r.app.nameEditing, r.input.readOnly, r.shown('project-name-accept')], [false, true, false]);
    assert.equal(r.input.disabled, true, 'the field takes no keys at all');
  });
}

test('hovering the field shows its buttons and leaving hides them; the ones away in edit mode stay away', () => {
  const r = mount();
  const field = doc.querySelector('.project-name-field');
  field.dispatch('mouseenter');
  assert.ok(field.classList.contains('name-hover'));
  field.dispatch('mouseleave');
  assert.ok(!field.classList.contains('name-hover'));
  r.$('project-name-edit').click();
  r.$('project-name-edit').click();
  assert.equal(r.app.nameEditing, true, 'a second open while editing changes nothing');
});

test('Enter or Escape that belongs to an IME composition neither renames nor leaves the editor', () => {
  const r = mount();
  r.$('project-name-edit').click();
  r.type('ガンマ');
  r.input.dispatch('keydown', { key: 'Enter', isComposing: true });
  r.input.dispatch('keydown', { key: 'Escape', isComposing: true });
  assert.deepEqual([r.renamed, r.app.nameEditing, r.input.value], [[], true, 'ガンマ']);
  r.key('Enter');
  assert.deepEqual(r.renamed, [['a', 'ガンマ']]);
});
