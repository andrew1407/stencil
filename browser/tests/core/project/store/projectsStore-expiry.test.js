// js/core/project/store/projectsStore.js expiry: the period presets, the stored expiresAt, the
// expiring-soon window, renewal and the sweep. Split from projectsStore.test.js.
import { test } from 'node:test';
import assert from 'node:assert';
import {
  ProjectsStore, EXPIRY_MS, WARN_MS, periodMs, addPeriod, PERIOD_MS, DEFAULT_PERIOD,
} from '../../../../js/core/project/store/projectsStore.js';
import { expiryStamp, MAX_STAMP } from '../../../../js/core/project/meta/projectPeriods.js';
import { createMemoryStorage, metaRow as meta } from '../../../helpers/memoryStorage.js';

// Map-backed localStorage shim (shared helper): exposes keys() for the store's
// enumeration, and `throwOnSet` for the QuotaExceededError path.
const makeShim = (opts = {}) => createMemoryStorage({}, opts);

test('periodMs / addPeriod presets (fixed durations); mirror core', () => {
  const DAY = 24 * 60 * 60 * 1000;
  assert.strictEqual(periodMs('day'), DAY);
  assert.strictEqual(periodMs('week'), 7 * DAY);
  assert.strictEqual(periodMs('week'), EXPIRY_MS);
  assert.strictEqual(periodMs('fortnight'), 14 * DAY);
  assert.strictEqual(periodMs('month'), 30 * DAY);
  assert.strictEqual(periodMs('3month'), 90 * DAY);
  assert.strictEqual(periodMs('6month'), 180 * DAY);
  assert.strictEqual(periodMs('year'), 365 * DAY);
  // Unknown / empty → one week.
  assert.strictEqual(periodMs(''), 7 * DAY);
  assert.strictEqual(periodMs('decade'), 7 * DAY);
  assert.strictEqual(addPeriod(1000, 'day'), 1000 + DAY);
  assert.strictEqual(PERIOD_MS.week, EXPIRY_MS);
});

test('expiry keyed on stored expiresAt; 0/absent == keep forever', () => {
  const s = new ProjectsStore(makeShim());
  const now = 1_000_000_000;
  assert.strictEqual(s.isExpired(meta('a', { expiresAt: now + 1000 }), now), false);
  assert.strictEqual(s.isExpired(meta('a', { expiresAt: now - 1 }), now), true);
  assert.strictEqual(s.isExpired(meta('a', { expiresAt: 0 }), now), false); // keep forever
  assert.strictEqual(s.expiresAt(meta('a', { expiresAt: now + 1000 })), now + 1000);
  assert.strictEqual(s.expiresAt(meta('a', { expiresAt: 0 })), null); // keep forever
});

test('an expiresAt that is no number keeps the project: it is never compared as a date', () => {
  const s = new ProjectsStore(makeShim());
  for (const bad of ['1', '2001-01-01', true, {}, [5]]) {
    assert.strictEqual(s.isExpired(meta('a', { expiresAt: bad }), 1_000_000_000), false, String(bad));
    assert.strictEqual(s.expiresAt(meta('a', { expiresAt: bad })), null);
    assert.strictEqual(s.isExpiringSoon(meta('a', { expiresAt: bad }), 0), false);
  }
  assert.strictEqual(periodMs('constructor'), EXPIRY_MS, 'an inherited name is no preset');
  assert.strictEqual(addPeriod(1000, '__proto__'), 1000 + EXPIRY_MS);
});

test('a negative, tiny or non-finite expiresAt is expired; a later one is clamped to MAX_STAMP', () => {
  const s = new ProjectsStore(makeShim());
  for (const bad of [-1, -1e15, 0.5, Number.MIN_VALUE, NaN, Infinity, -Infinity]) {
    assert.strictEqual(expiryStamp(bad), -1, String(bad));
    assert.strictEqual(s.isExpired(meta('a', { expiresAt: bad }), 0), true, String(bad));
    assert.strictEqual(s.isExpiringSoon(meta('a', { expiresAt: bad }), 0), false, String(bad));
  }
  assert.strictEqual(expiryStamp(1), 1, 'one ms past the epoch is a date');
  assert.strictEqual(expiryStamp(1e300), MAX_STAMP);
  assert.strictEqual(expiryStamp(1234.9), 1234, 'cut to whole ms');
  assert.strictEqual(s.isExpired(meta('a', { expiresAt: 1e300 }), Date.now()), false);
});

test('isExpiringSoon: true from WARN_MS before expiry up to it, false further out, once expired, or kept forever', () => {
  const s = new ProjectsStore(makeShim());
  const now = 1_000_000_000;
  // [expiresAt, soon?, why]
  for (const [expiresAt, want, why] of [
    [now + (WARN_MS / 2), true, 'within WARN_MS'],
    [now + WARN_MS, true, 'exactly WARN_MS remaining'],
    [now + WARN_MS + 1, false, 'just past WARN_MS'],
    [now + (2 * WARN_MS), false, 'further out'],
    [0, false, 'kept forever'],
    [now - 1, false, 'already expired: it gets the expired treatment'],
  ]) assert.strictEqual(s.isExpiringSoon(meta('a', { expiresAt }), now), want, why);
  assert.strictEqual(s.isExpired(meta('a', { expiresAt: now - 1 }), now), true);
});

test('setExpiration sets fields exactly, no updatedAt bump', () => {
  const s = new ProjectsStore(makeShim());
  s.upsert(meta('a', { updatedAt: 5000 }), { image: null, layout: {} });
  const updatedAt = s.getMeta('a').updatedAt;
  const m = s.setExpiration('a', { expiresAt: 9999, refreshPeriod: 'month', autoRefresh: false });
  assert.strictEqual(m.expiresAt, 9999);
  assert.strictEqual(m.refreshPeriod, 'month');
  assert.strictEqual(m.autoRefresh, false);
  assert.strictEqual(s.getMeta('a').updatedAt, updatedAt);
  // Empty period normalises to the default; keep-forever via 0.
  s.setExpiration('a', { expiresAt: 0, refreshPeriod: '' });
  assert.strictEqual(s.getMeta('a').refreshPeriod, DEFAULT_PERIOD);
  assert.strictEqual(s.getMeta('a').expiresAt, 0);
  assert.strictEqual(s.setExpiration('missing', { expiresAt: 1 }), null);
});

test('renew sets expiresAt = now + refresh period (not updatedAt)', () => {
  const s = new ProjectsStore(makeShim());
  s.upsert(meta('a', { refreshPeriod: 'month', expiresAt: 1 }), { image: null, layout: {} });
  const now = 1_000_000_000;
  const renewed = s.renew('a', now);
  assert.strictEqual(renewed.expiresAt, now + periodMs('month'));
  assert.strictEqual(s.isExpired(s.getMeta('a'), now), false);
});

test('renew returns null for a missing project', () => {
  const s = new ProjectsStore(makeShim());
  assert.strictEqual(s.renew('nope', 123), null);
});

test('sweepExpired removes only expired, keeps keep-forever, returns ids', () => {
  const shim = makeShim();
  const s = new ProjectsStore(shim);
  const now = 10 * EXPIRY_MS;
  s.upsert(meta('fresh', { expiresAt: now + EXPIRY_MS }), { image: null, layout: {} });
  s.upsert(meta('old', { expiresAt: now - 5000 }), { image: null, layout: {} });
  s.upsert(meta('keep', { expiresAt: 0 }), { image: null, layout: {} }); // keep forever
  const removed = s.sweepExpired(now);
  assert.deepStrictEqual(removed, ['old']);
  assert.ok(s.getMeta('fresh'));
  assert.ok(s.getMeta('keep'));
  assert.strictEqual(s.getMeta('old'), null);
});
