// Visuals ▸ Top menu look (js/core/settings/toolbarLayout.js): the canon is the default, a saved layout is
// repaired against it, the moves keep every item exactly once, and the default is stored as no key.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

const store = installMemoryStorage()._map;
const L = await import('../../../js/core/settings/toolbarLayout.js');

const ids = (layout) => layout.sections.flatMap((s) => s.items.map((it) => it.id));
const sec = (layout, id) => layout.sections.find((s) => s.id === id);

test('the default is the canon, in order, nothing excluded', () => {
  const d = L.defaultToolbarLayout();
  assert.deepEqual(d.sections.map((s) => s.id), L.TOOLBAR_CANON.sections.map((s) => s.id));
  assert.deepEqual(ids(d), L.TOOLBAR_CANON.sections.flatMap((s) => s.items.map((it) => it.id)));
  assert.ok(d.sections.every((s) => !s.hidden && s.items.every((it) => !it.hidden)));
});

test('a surface without an item never sees it', () => {
  const known = new Set(ids(L.defaultToolbarLayout()).filter((id) => id !== 'voiceChat'));
  assert.ok(!ids(L.defaultToolbarLayout(known)).includes('voiceChat'));
});

test('repair: unknown and repeated ids go, a missing item returns home, an empty section goes', () => {
  const fixed = L.normalizeToolbarLayout({ sections: [
    { id: 'mine', title: '  My   tools ', items: ['undo', 'nope', { id: 'undo' }, { id: 'redo', hidden: true }] },
    { id: 'empty', title: 'Empty', items: [] },
  ] });
  assert.deepEqual(fixed.sections[0], { id: 'mine', title: 'My tools', hidden: false, items: [{ id: 'undo', hidden: false }, { id: 'redo', hidden: true }] });
  assert.equal(sec(fixed, 'empty'), undefined);
  assert.equal(new Set(ids(fixed)).size, ids(L.defaultToolbarLayout()).length, 'every item exactly once');
  assert.ok(sec(fixed, 'edit').items.some((it) => it.id === 'flip'), 'flip went back to Edit');
});

test('a repeated section id drops that section whole; sections past sectionsMax are not read', () => {
  const dup = L.normalizeToolbarLayout({ sections: [
    { id: 'mine', title: 'Mine', items: ['undo'] },
    { id: 'mine', title: 'Again', items: ['redo'] },
  ] });
  assert.equal(dup.sections.filter((s) => s.id === 'mine').length, 1);
  assert.deepEqual(sec(dup, 'mine').items.map((it) => it.id), ['undo']);
  assert.notEqual(sec(dup, 'mine').items.some((it) => it.id === 'redo'), true, 'the repeat\'s items went home');
  assert.ok(L.TOOLBAR_CANON.sectionsMax >= ids(L.defaultToolbarLayout()).length, 'every item can have its own section');
  const flood = Array.from({ length: L.TOOLBAR_CANON.sectionsMax }, (_, i) => ({ id: `s${i}`, items: [] }));
  const late = L.normalizeToolbarLayout({ sections: [...flood, { id: 'late', title: 'Late', items: ['undo'] }] });
  assert.equal(sec(late, 'late'), undefined, 'the section past the cap is not read');
  const many = L.normalizeToolbarLayout({ sections: Array.from({ length: 100000 }, () => ({ id: 'x', items: ['undo'] })) });
  assert.equal(many.sections.filter((s) => s.id === 'x').length, 1);
});

test('the item that opens the editor can never be left out, nor its section', () => {
  const d = L.defaultToolbarLayout();
  const s = sec(d, 'settings');
  s.hidden = true;
  s.items.find((it) => it.id === 'visuals').hidden = true;
  const fixed = sec(L.normalizeToolbarLayout(d), 'settings');
  assert.equal(fixed.hidden, false);
  assert.equal(fixed.items.find((it) => it.id === 'visuals').hidden, false);
});

test('moves: within a section, across sections, and a section emptied by the move goes', () => {
  let l = L.defaultToolbarLayout();
  l = L.moveToolbarItem(l, 'redo', 'edit', 0);
  assert.equal(sec(l, 'edit').items[0].id, 'redo');
  l = L.moveToolbarItem(l, 'redo', 'edit', 3);
  assert.deepEqual(sec(l, 'edit').items.slice(0, 3).map((it) => it.id), ['filter', 'pageFit', 'redo']);
  l = L.moveToolbarItem(l, 'formula', 'page');
  assert.equal(sec(l, 'formula'), undefined);
  assert.equal(sec(l, 'page').items.at(-1).id, 'formula');
  l = L.moveToolbarSection(l, 'settings', 0);
  assert.equal(l.sections[0].id, 'settings');
  l = L.moveToolbarSection(l, 'settings', 3);
  assert.equal(l.sections[2].id, 'settings');
});

test('new sections are New Section, New Section 1, … and hold the dropped item', () => {
  let l = L.defaultToolbarLayout();
  l = L.newToolbarSection(l, 'chat');
  l = L.newToolbarSection(l, 'console');
  l = L.newToolbarSection(l, 'script');
  assert.deepEqual(l.sections.slice(-3).map((s) => [s.title, s.items.map((it) => it.id)]),
    [['New Section', ['chat']], ['New Section 1', ['console']], ['New Section 2', ['script']]]);
  assert.equal(L.nextSectionTitle(['New Section', 'New Section 2']), 'New Section 1');
});

test('the default is stored as no key; a custom one round-trips and is heard', () => {
  const heard = [];
  const off = L.onToolbarLayout((l) => heard.push(l));
  const custom = L.newToolbarSection(L.defaultToolbarLayout(), 'chat');
  L.saveToolbarLayout(custom);
  assert.ok(store.has(L.TOOLBAR_LAYOUT_KEY));
  assert.deepEqual(L.loadToolbarLayout(), custom);
  L.saveToolbarLayout(L.defaultToolbarLayout());
  assert.equal(store.has(L.TOOLBAR_LAYOUT_KEY), false);
  assert.equal(heard.length, 2);
  off();
  store.set(L.TOOLBAR_LAYOUT_KEY, '{not json');
  assert.ok(L.isDefaultToolbarLayout(L.loadToolbarLayout()), 'a broken key reads as the default');
});

test('a section title colour is kept only as #rrggbb, stored as no key when it is the default', () => {
  const read = L.normalizeToolbarLayout({ sections: [
    { id: 'image', title: 'Image', color: '#F0A', items: ['saveImage'] },
    { id: 'edit', title: 'Edit', color: 'red', items: ['undo'] },
  ] });
  assert.equal(sec(read, 'image').color, '#ff00aa');
  assert.ok(!('color' in sec(read, 'edit')), 'unreadable: the theme\'s own');
  const painted = L.colorToolbarSection(L.defaultToolbarLayout(), 'image', '#123456');
  assert.equal(sec(painted, 'image').color, '#123456');
  assert.ok(!L.isDefaultToolbarLayout(painted));
  const cleared = L.colorToolbarSection(painted, 'image', '');
  assert.ok(!('color' in sec(cleared, 'image')));
  assert.ok(L.sameToolbarLayout(cleared, L.defaultToolbarLayout()), 'cleared is the default again');
});
