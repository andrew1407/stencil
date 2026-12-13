// The Top menu look board's section rename (js/ui/toolbarLook/board.js): the pencil opens a field over the title,
// Enter keeps the name and Escape drops it — unless the key belongs to an IME composition, which it only ends.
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
  return { root, saved, input, was: board.get().sections[0].title, key: (key, more = {}) => input.dispatch('keydown', { key, ...more }) };
};

test('Enter keeps the typed section name; one that confirms an IME candidate leaves the field open', () => {
  const r = renaming();
  r.input.value = '図形';
  r.key('Enter', { isComposing: true });
  assert.deepEqual([r.saved, r.root.querySelector('.tl-rename-input')], [[], r.input], 'still composing: nothing kept');
  r.key('Enter');
  assert.deepEqual([r.saved, r.root.querySelector('.tl-rename-input')], [['図形'], null]);
});

test('Escape drops the edit; one that cancels an IME candidate leaves the field open', () => {
  const r = renaming();
  r.input.value = 'Other';
  r.key('Escape', { isComposing: true });
  assert.equal(r.root.querySelector('.tl-rename-input'), r.input);
  r.key('Escape');
  assert.deepEqual([r.saved, r.root.querySelector('.tl-sec-title').textContent], [[], r.was]);
});

test('a section name typed with markup is drawn as text, in the title and in the pencil\'s label', () => {
  const r = renaming();
  const hostile = '<img src=x onerror=alert(1)>"&';
  r.input.value = hostile;
  r.key('Enter');
  assert.deepEqual(r.saved, [hostile], 'kept as typed');
  assert.equal(descendants(r.root).filter((el) => el.tagName === 'IMG').length, 0, 'no element made from the name');
  const pencil = r.root.querySelector('.tl-rename');
  assert.equal(pencil.getAttribute('aria-label'), 'Rename &lt;img src=x onerror=alert(1)&gt;&quot;&amp;');
  assert.match(r.root.innerHTML, /class="tl-sec-title"[^>]*>&lt;img src=x onerror=alert\(1\)&gt;&quot;&amp;</);
});
