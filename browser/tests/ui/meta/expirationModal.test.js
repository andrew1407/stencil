// The Expiration window (js/ui/meta/expirationModal.js): it opens on a project's stored expiry, a period or a
// calendar day moves the working date, keep-forever clears it, and only Save writes — saying what was stored.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const notes = [];
const doc = installDom({ autoCreateById: true }, {
  window: { matchMedia: () => ({ matches: true }), innerWidth: 1000, innerHeight: 800, addEventListener() {}, removeEventListener() {} },
  matchMedia: () => ({ matches: true }),
});
const box = createStubElement('div', { getBoundingClientRect: () => ({ left: 0, top: 0, width: 200, height: 100, right: 200, bottom: 100 }) });
const overlay = doc.register('expiration-modal-overlay', createStubElement('div', { querySelector: (sel) => (sel === '.app-modal' ? box : null) }));
doc.register('notify-balloon', createStubElement('div', { notify: (m, kind) => notes.push([m, kind]) }));
const grid = doc.getElementById('expiration-cal-grid');
Object.defineProperty(grid, 'innerHTML', { get: () => '', set: (v) => { if (!v) grid.children.length = 0; } });

const { StencilExpirationModal } = await import('../../../js/ui/meta/expirationModal.js');
const { addPeriod, DEFAULT_PERIOD } = await import('../../../js/core/project/store/projectsStore.js');

const NOON = new Date(2030, 5, 15, 12, 0, 0).getTime();   // 15 June 2030, a Saturday
const DAY = 24 * 60 * 60 * 1000;
const $ = (id) => doc.getElementById(id);
const metas = new Map();
const saves = [];
let peers = null;
const app = {
  storage: { store: { getMeta: (id) => metas.get(id) ?? null } },
  projectTransfer: { setProjectExpiration: (id, opts) => { saves.push([id, opts]); return metas.has(id) ? { ...metas.get(id), ...opts } : null; } },
  tabs: { onProjectsChanged: (cb) => { peers = cb; } },
};
const modal = new StencilExpirationModal();
modal.wire(app);

const openOn = (t, meta) => {
  t.mock.timers.reset();
  t.mock.timers.enable({ apis: ['Date'], now: NOON });
  notes.length = 0; saves.length = 0;
  metas.clear();
  metas.set(meta.id, meta);
  const seen = [];
  modal.openFor(meta.id, { onSaved: (m) => seen.push(m) });
  return seen;
};
const days = () => grid.children.filter((c) => c.tagName === 'BUTTON');
const day = (n) => days().find((c) => c.textContent === String(n));
const change = (id, props) => { Object.assign($(id), props); $(id).dispatch('change'); };

test('it opens on the stored expiry: its month, its day marked, the past days dead', (t) => {
  openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY, refreshPeriod: 'month', autoRefresh: false });
  assert.ok(overlay.classList.contains('modal-open'));
  assert.equal($('expiration-project').textContent, 'Trip');
  assert.deepEqual([$('expiration-keep').checked, $('expiration-period').value, $('expiration-auto').checked], [false, 'month', false]);
  assert.equal($('expiration-cal-title').textContent, 'June 2030');
  assert.equal(days().length, 30);
  assert.ok(day(20).classList.contains('is-expiry') && day(15).classList.contains('is-today'));
  assert.deepEqual([day(14).disabled, day(15).disabled], [true, false], 'yesterday cannot be picked, today can');
  assert.equal($('expiration-prev').disabled, true, 'the calendar does not page into the past');
  assert.equal(grid.children.filter((c) => c.classList.contains('exp-cal-empty')).length, 5, 'June 2030 starts on a Saturday, Monday first');
});

test('a picked day expires through its last millisecond, and Save stores it with the period and the auto-refresh', (t) => {
  const seen = openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY });
  day(28).dispatch('click');
  assert.ok(day(28).classList.contains('is-expiry') && !day(20).classList.contains('is-expiry'));
  change('expiration-auto', { checked: false });
  $('expiration-save').dispatch('click');
  const end = new Date(2030, 5, 28, 23, 59, 59, 999).getTime();
  assert.deepEqual(saves, [['a', { expiresAt: end, refreshPeriod: DEFAULT_PERIOD, autoRefresh: false }]]);
  assert.equal(seen.length, 1, 'the caller re-lists');
  assert.deepEqual(notes, [[`Expires ${new Date(end).toLocaleDateString()}`, 'ok']]);
  assert.ok(!overlay.classList.contains('modal-open'));
});

test('keep forever clears the date and greys the pickers; unticked, the period seeds one again', (t) => {
  openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY, refreshPeriod: 'week' });
  change('expiration-keep', { checked: true });
  assert.equal($('expiration-when').textContent, 'never (kept forever)');
  assert.deepEqual([$('expiration-period').disabled, $('expiration-refresh').disabled], [true, true]);
  assert.ok(!days().some((c) => c.classList.contains('is-expiry')));
  day(28).dispatch('click');
  assert.equal($('expiration-when').textContent, 'never (kept forever)', 'a day pressed while kept picks nothing');
  $('expiration-save').dispatch('click');
  assert.deepEqual(saves, [['a', { expiresAt: 0, refreshPeriod: 'week', autoRefresh: true }]]);
  assert.deepEqual(notes, [['Project kept forever', 'ok']]);
  openOn(t, { id: 'a', name: 'Trip', expiresAt: 0, refreshPeriod: 'week' });
  assert.equal($('expiration-keep').checked, true, 'no stored date opens as kept');
  change('expiration-keep', { checked: false });
  assert.equal($('expiration-when').textContent, new Date(addPeriod(NOON, 'week')).toLocaleDateString());
});

test('a new period, or Refresh, counts from now and turns the calendar to that month', (t) => {
  openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY });
  change('expiration-period', { value: '3month' });
  assert.equal($('expiration-cal-title').textContent, 'September 2030');
  assert.equal($('expiration-prev').disabled, false);
  $('expiration-prev').dispatch('click');
  $('expiration-prev').dispatch('click');
  $('expiration-prev').dispatch('click');
  $('expiration-prev').dispatch('click');
  assert.equal($('expiration-cal-title').textContent, 'June 2030', 'paging back stops at this month');
  for (let i = 0; i < 7; i++) $('expiration-next').dispatch('click');
  assert.equal($('expiration-cal-title').textContent, 'January 2031', 'and forward rolls the year');
  $('expiration-refresh').dispatch('click');
  $('expiration-save').dispatch('click');
  assert.deepEqual(saves, [['a', { expiresAt: addPeriod(NOON, '3month'), refreshPeriod: '3month', autoRefresh: true }]]);
});

test('Cancel stores nothing; a project gone by Save is said so, not reported stored', (t) => {
  const seen = openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY });
  day(28).dispatch('click');
  $('expiration-cancel').dispatch('click');
  assert.deepEqual([saves, notes], [[], []]);
  assert.ok(!overlay.classList.contains('modal-open'));
  modal.openFor('nosuch');
  assert.ok(!overlay.classList.contains('modal-open'), 'an unknown project opens nothing');
  modal.openFor('a', { onSaved: (m) => seen.push(m) });
  metas.clear();
  $('expiration-save').dispatch('click');
  assert.deepEqual(notes, [['Could not set the expiration — the project is no longer here', 'fail']]);
  assert.deepEqual(seen, []);
});

test('another tab\'s change to the open project is shown at once', (t) => {
  openOn(t, { id: 'a', name: 'Trip', expiresAt: NOON + 5 * DAY });
  metas.set('a', { id: 'a', name: 'Renamed', expiresAt: 0 });
  peers();
  assert.deepEqual([$('expiration-project').textContent, $('expiration-keep').checked], ['Renamed', true]);
  $('expiration-cancel').dispatch('click');
});
