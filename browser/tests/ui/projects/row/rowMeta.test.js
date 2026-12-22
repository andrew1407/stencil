// What a project row says about its expiry (js/ui/projects/row/meta.js): a project kept forever
// says so, rather than saying nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRowMeta } from '../../../../js/ui/projects/row/meta.js';
import * as periods from '../../../../js/core/project/meta/projectPeriods.js';

const DAY = 24 * 60 * 60 * 1000;
const store = {
  isExpired: (m) => periods.isExpired(m, Date.now()),
  expiresAt: (m) => periods.expiresAt(m),
  isExpiringSoon: (m) => periods.isExpiringSoon(m, Date.now()),
};
const { expiryLabel } = createRowMeta(store);

test('a project kept forever reads "never expires"', () => {
  assert.deepEqual(expiryLabel({ expiresAt: 0 }), { text: 'never expires', expired: false, soon: false });
  assert.equal(expiryLabel({}).text, 'never expires');
});

test('a dated project counts its days down, and a lapsed one is EXPIRED', (t) => {
  // expiryLabel reads Date.now() again: on a real clock a pause past 1 s turns "in 1 day" into EXPIRED.
  t.mock.timers.enable({ apis: ['Date'], now: 1_700_000_000_000 });
  assert.equal(expiryLabel({ expiresAt: Date.now() + 10 * DAY - 1000 }).text, 'expires in 10 days');
  assert.equal(expiryLabel({ expiresAt: Date.now() + 1000 }).text, 'expires in 1 day');
  assert.equal(expiryLabel({ expiresAt: Date.now() - 1000 }).text, 'EXPIRED');
});

test('the row menu\'s Set expiration opens the window for that row, and a save there re-lists the projects', async (t) => {
  const { mountProjectsModal } = await import('../../../helpers/projectsModalRig.js');
  const metas = [{ id: 'a', name: 'Trip', updatedAt: 2 }, { id: 'b', name: 'Plan', updatedAt: 1 }];
  const m = await mountProjectsModal(t, { metas, mode: 'none' });
  const opened = [];
  m.doc.querySelector = (sel) => (sel === 'stencil-expiration-modal' ? { openFor: (id, anchors) => opened.push([id, anchors]) } : null);
  m.change('projects-filter', 'all');
  const row = m.rows().find((r) => r.dataset.id === 'b');
  row._menuItems().find((it) => it?.label === 'Set expiration').onClick('at the item');
  const [[id, { from, onSaved }]] = opened;
  assert.deepEqual([id, from], ['b', 'at the item']);
  metas.push({ id: 'c', name: 'Saved meanwhile', updatedAt: 3 });
  onSaved();
  assert.ok(m.rows().some((r) => r.dataset.id === 'c'), 'the list is drawn again from the store');
});