// The Top menu look board's section head (js/ui/toolbarLook/board.js, boardHead.js): the pencil opens a field with ✓/✗,
// Enter keeps a name that is not empty and Escape drops it, unless the key belongs to an IME composition; the reset
// chip puts a title's colour back. Nodes are compared by identity: a structural diff walks the whole circular rig.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom, descendants } from '../../helpers/menuDom.js';

const doc = installMenuDom();
globalThis.CSS = { escape: (s) => String(s) };
globalThis.matchMedia = () => ({ matches: true });
const { wireBoard } = await import('../../../js/ui/toolbarLook/board.js');
const { defaultToolbarLayout } = await import('../../../js/core/settings/toolbarLayout.js');

const renaming = () => {
  const root = doc.createElement('div');
  doc.body.appendChild(root);
  const saved = [];
  const board = wireBoard(root, { onChange: (layout) => saved.push(layout.sections[0].title) });
  board.set(defaultToolbarLayout());
  // The rig's events do not bubble and its closest() speaks no descendant selector: the pencil is no item.
  const pencil = root.querySelector('.tl-rename'), closest = pencil.closest;
  pencil.closest = (sel) => (sel.includes(' ') ? null : closest(sel));
  root.dispatch('click', { target: pencil, detail: 1 });
  const input = root.querySelector('.tl-rename-input');
  return {
    root, saved, input, board, was: board.get().sections[0].title,
    key: (key, more = {}) => input.dispatch('keydown', { key, ...more }),
    type: (v) => { input.value = v; input.dispatch('input', {}); },
    accept: () => root.querySelector('.name-edit-accept'),
  };
};

test('Enter keeps the typed section name; one that confirms an IME candidate leaves the field open', () => {
  const r = renaming();
  r.type('図形');
  r.key('Enter', { isComposing: true });
  assert.deepEqual(r.saved, [], 'still composing: nothing kept');
  assert.ok(r.root.querySelector('.tl-rename-input') === r.input, 'the field stays open');
  r.key('Enter');
  assert.deepEqual(r.saved, ['図形']);
  assert.ok(r.root.querySelector('.tl-rename-input') === null);
});

test('Escape drops the edit; one that cancels an IME candidate leaves the field open', () => {
  const r = renaming();
  r.type('Other');
  r.key('Escape', { isComposing: true });
  assert.ok(r.root.querySelector('.tl-rename-input') === r.input);
  r.key('Escape');
  assert.deepEqual([r.saved, r.root.querySelector('.tl-sec-title').textContent], [[], r.was]);
});

test('a section name typed with markup is drawn as text, in the title and in the pencil\'s label', () => {
  const r = renaming();
  const hostile = '<img src=x onerror=alert(1)>"&';
  r.type(hostile);
  r.key('Enter');
  assert.deepEqual(r.saved, [hostile], 'kept as typed');
  assert.equal(descendants(r.root).filter((el) => el.tagName === 'IMG').length, 0, 'no element made from the name');
  const pencil = r.root.querySelector('.tl-rename');
  assert.equal(pencil.getAttribute('aria-label'), 'Rename &lt;img src=x onerror=alert(1)&gt;&quot;&amp;');
  assert.match(r.root.innerHTML, /class="tl-sec-title"[^>]*>&lt;img src=x onerror=alert\(1\)&gt;&quot;&amp;</);
});

test('an empty name is refused: ✓ goes dim with the reason, the field is marked, and Enter keeps nothing', () => {
  const r = renaming();
  r.type('   ');
  assert.equal(r.accept().disabled, true);
  assert.equal(r.accept().dataset.title, 'A section needs a name');
  assert.ok(r.input.classList.contains('tl-invalid'));
  r.key('Enter');
  assert.deepEqual(r.saved, []);
  assert.ok(r.root.querySelector('.tl-rename-input') === r.input, 'still open for a real name');
  r.type('Fine');
  assert.equal(r.accept().disabled, false);
  assert.ok(!r.input.classList.contains('tl-invalid'));
});

test('renaming, the head shows only the field and its ✓/✗; ✗ drops the edit', () => {
  const r = renaming();
  assert.ok(r.root.querySelector('.tl-sec-head').classList.contains('tl-renaming'), 'pencil, palette and reset give way');
  assert.equal(r.root.querySelectorAll('.tl-edit-chip').length, 2);
  r.type('Other');
  r.root.querySelector('.name-edit-cancel').dispatch('click', {});
  assert.deepEqual(r.saved, []);
  assert.equal(r.root.querySelector('.tl-sec-title').textContent, r.was);
});

test('a coloured title wears its colour, its reset chip shows only while it has one, and a click on it clears it', () => {
  const r = renaming();
  r.key('Escape');
  const layout = r.board.get();
  r.board.set({ sections: layout.sections.map((s, i) => (i ? s : { ...s, color: '#ff0000' })) });
  assert.equal(r.root.querySelector('.tl-sec-title').getAttribute('style'), 'color:#ff0000;--section-ink:#ff0000');
  assert.equal(r.root.querySelector('.tl-color').getAttribute('style'), null, 'the palette chip keeps its own ink');
  const [reset, plain] = r.root.querySelectorAll('.tl-color-reset');
  assert.equal(reset.getAttribute('style'), null, 'coloured: its reset shows');
  assert.equal(plain.getAttribute('style'), 'display:none', 'uncoloured: none');
  const closest = reset.closest;
  reset.closest = (sel) => (sel.includes(' ') ? null : closest(sel));
  r.root.dispatch('click', { target: reset, detail: 1 });
  assert.equal(r.board.get().sections[0].color, undefined, 'back to the theme');
  assert.equal(r.root.querySelector('.tl-sec-title').style.color, '');
});
