// The projects list's session preferences (js/ui/projects/list/prefs.js): a stored value the list does not know —
// junk, another shape, a storage that throws — reads as the default, and the search scope decides what a row matches on.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createMemoryStorage } from '../../../helpers/memoryStorage.js';

const { createListPrefs } = await import('../../../../js/ui/projects/list/prefs.js');
const { SORT_MODES, DEFAULT_SORT_MODE } = await import('../../../../js/ui/projects/window/projectSort.js');

const KEYS = { sort: 'stencil_projects_sortmode', order: 'stencil_projects_order', scope: 'stencil_projects_searchmode' };
const prefsOver = (stored = {}) => {
  const session = createMemoryStorage(Object.fromEntries(Object.entries(stored).map(([k, v]) => [KEYS[k], v])));
  globalThis.window = { sessionStorage: session };
  const sortEl = { value: '' }, searchModeEl = { value: '' };
  return { prefs: createListPrefs({ sortEl, searchModeEl }), sortEl, searchModeEl, session };
};
const OTHER_SORT = SORT_MODES.find((m) => m !== DEFAULT_SORT_MODE);

// [what the session holds, the sort mode, the search scope, the manual order]
const STORED = [
  ['nothing', {}, DEFAULT_SORT_MODE, 'common', []],
  ['a known sort, scope and order', { sort: OTHER_SORT, scope: 'keywords', order: '["b","a"]' }, OTHER_SORT, 'keywords', ['b', 'a']],
  ['an unknown sort and scope', { sort: 'by-colour', scope: '__proto__' }, DEFAULT_SORT_MODE, 'common', []],
  ['an order that is not JSON', { order: '[oops' }, DEFAULT_SORT_MODE, 'common', []],
  ['an order that is not a list', { order: '{"0":"a","length":1}' }, DEFAULT_SORT_MODE, 'common', []],
  ['an order stored as null', { order: 'null' }, DEFAULT_SORT_MODE, 'common', []],
];
for (const [name, stored, sort, scope, order] of STORED) {
  test(`the session holds ${name}: sort ${sort}, scope ${scope}, ${order.length} rows ordered by hand`, () => {
    const { prefs, sortEl, searchModeEl } = prefsOver(stored);
    assert.deepEqual([prefs.sortMode(), sortEl.value, searchModeEl.value, prefs.loadOrder()], [sort, sort, scope, order]);
  });
}

test('a session storage that throws reads as the defaults and a choice still holds for the window', () => {
  const refuse = () => { throw new Error('denied'); };
  globalThis.window = { get sessionStorage() { return { getItem: refuse, setItem: refuse }; } };
  const sortEl = { value: '' };
  const prefs = createListPrefs({ sortEl, searchModeEl: null });
  assert.deepEqual([prefs.sortMode(), prefs.loadOrder()], [DEFAULT_SORT_MODE, []]);
  prefs.setSortMode(OTHER_SORT);
  prefs.saveOrder(['a']);
  assert.deepEqual([prefs.sortMode(), sortEl.value], [OTHER_SORT, OTHER_SORT]);
});

test('a choice is stored for the next open of the list', () => {
  const { prefs, session } = prefsOver();
  prefs.setSortMode(OTHER_SORT);
  prefs.setSearchMode('names');
  prefs.saveOrder(['x', 'y']);
  assert.deepEqual([session.getItem(KEYS.sort), session.getItem(KEYS.scope), session.getItem(KEYS.order)], [OTHER_SORT, 'names', '["x","y"]']);
  globalThis.window = { sessionStorage: session };
  const again = createListPrefs({ sortEl: null, searchModeEl: null });
  assert.deepEqual([again.sortMode(), again.loadOrder()], [OTHER_SORT, ['x', 'y']]);
});

// [the scope, the query, whether a row named "Harbour" with the keyword "boats" matches]
const MATCHES = [
  ['common', 'harb', true], ['common', 'boat', true], ['common', 'zzz', false],
  ['names', 'harb', true], ['names', 'boat', false],
  ['keywords', 'boat', true], ['keywords', 'harb', false],
  ['keywords', '   ', true],
];
for (const [scope, q, hit] of MATCHES) {
  test(`scope ${scope}, query ${JSON.stringify(q)}: the row ${hit ? 'matches' : 'does not match'}`, () => {
    const { prefs } = prefsOver();
    prefs.setSearchMode(scope);
    assert.equal(prefs.matchRow('Harbour', ['boats'], q), hit);
    assert.equal(prefs.matchRow(null, null, q), !q.trim(), 'a row with no name and no keywords matches only an empty query');
  });
}
