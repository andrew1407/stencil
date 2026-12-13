import { test } from 'node:test';
import assert from 'node:assert/strict';
import { matchEntries, trackableSource, reconcileLedger, originOf } from '../../../src/lib/prefs/ledger.js';

const e = (over = {}) => ({ source: '', resource: '', name: '', count: 1, t: 0, ...over });

// Editor that handed off `src`; old enough (t far in the past) to be past the grace window.
const led = (src, editorUrl = 'http://localhost:8080/', t = 0) =>
  e({ source: src, name: 'i.png', editorUrl, t });
const NOW = 10 * 60 * 1000; // 10 min — well past RECONCILE_GRACE_MS for t:0 entries

test('trackableSource: only http(s) URLs are tracked', () => {
  assert.equal(trackableSource('https://a.example/i.png'), true);
  assert.equal(trackableSource('http://a.example/i.png'), true);
  assert.equal(trackableSource('data:image/png;base64,AA'), false);
  assert.equal(trackableSource('blob:https://a.example/x'), false);
  assert.equal(trackableSource(''), false);
  assert.equal(trackableSource(null), false);
});

test('matchEntries: prefers exact source URL', () => {
  const entries = [
    e({ source: 'https://a.example/i.png', name: 'i.png', resource: 'https://a.example/p1' }),
    e({ source: 'https://a.example/i.png', name: 'i.png', resource: 'https://a.example/p2' }),
    e({ source: 'https://b.example/j.png', name: 'j.png' }),
  ];
  const m = matchEntries(entries, 'https://a.example/i.png', 'whatever.png');
  assert.equal(m.length, 2);
  assert.ok(m.every(x => x.source === 'https://a.example/i.png'));
});

test('matchEntries: falls back to name only when no source given', () => {
  const entries = [
    e({ source: '', name: 'photo.png' }),
    e({ source: 'https://a.example/photo.png', name: 'photo.png' }),
  ];
  // No source → match sourceless entries by name (avoids false-matching real URLs).
  const byName = matchEntries(entries, '', 'photo.png');
  assert.equal(byName.length, 1);
  assert.equal(byName[0].source, '');
  // Empty source AND empty name → no matches.
  assert.equal(matchEntries(entries, '', '').length, 0);
});

test('matchEntries: tolerates non-array input', () => {
  assert.deepEqual(matchEntries(null, 'https://a.example/i.png', 'i'), []);
  assert.deepEqual(matchEntries(undefined, '', ''), []);
});

test('originOf: extracts origin, empty on garbage', () => {
  assert.equal(originOf('http://localhost:8080/#x'), 'http://localhost:8080');
  assert.equal(originOf('https://a.example/i.png?q=1'), 'https://a.example');
  assert.equal(originOf('not a url'), '');
  assert.equal(originOf(null), '');
});

test('reconcileLedger: drops entries whose project was deleted (same editor)', () => {
  const entries = [led('https://a.example/keep.png'), led('https://a.example/gone.png')];
  const projects = [{ source: 'https://a.example/keep.png' }];
  const out = reconcileLedger(entries, projects, 'http://localhost:8080', NOW);
  assert.equal(out.length, 1);
  assert.equal(out[0].source, 'https://a.example/keep.png');
});

test('reconcileLedger: leaves entries for a DIFFERENT editor untouched', () => {
  const entries = [led('https://a.example/x.png', 'https://editor.example.com/')];
  // Reporting editor is localhost with no projects; the prod-editor entry stays.
  const out = reconcileLedger(entries, [], 'http://localhost:8080', NOW);
  assert.equal(out.length, 1);
});

test('reconcileLedger: keeps fresh entries (editor may not have saved yet)', () => {
  const fresh = led('https://a.example/just-opened.png', 'http://localhost:8080/', NOW); // t == now
  const out = reconcileLedger([fresh], [], 'http://localhost:8080', NOW);
  assert.equal(out.length, 1); // within grace window → not pruned despite no project
});

test('reconcileLedger: re-derives count from the number of live projects for the source', () => {
  const entries = [led('https://a.example/x.png')]; // count 1
  // Two live projects (an original + an "add a copy") share this source.
  const projects = [{ source: 'https://a.example/x.png' }, { source: 'https://a.example/x.png' }];
  const out = reconcileLedger(entries, projects, 'http://localhost:8080', NOW);
  assert.equal(out.length, 1);
  assert.equal(out[0].count, 2); // tracks reality, not a monotonic handoff tally
});

test('reconcileLedger: count moves back down when copies are removed', () => {
  const entries = [e({ source: 'https://a.example/x.png', name: 'i.png', editorUrl: 'http://localhost:8080/', t: 0, count: 5 })];
  const out = reconcileLedger(entries, [{ source: 'https://a.example/x.png' }], 'http://localhost:8080', NOW);
  assert.equal(out[0].count, 1); // 5 stale opens → 1 live project
});

test('reconcileLedger: empty registry prunes all stale same-editor entries', () => {
  const entries = [led('https://a.example/a.png'), led('https://a.example/b.png')];
  const out = reconcileLedger(entries, [], 'http://localhost:8080', NOW);
  assert.equal(out.length, 0);
});

test('reconcileLedger: tolerates bad input and never reorders survivors', () => {
  assert.deepEqual(reconcileLedger(null, [], 'http://localhost:8080', NOW), []);
  const entries = [led('https://a.example/1.png'), led('https://a.example/2.png')];
  const projects = [{ source: 'https://a.example/2.png' }, { source: 'https://a.example/1.png' }];
  const out = reconcileLedger(entries, projects, 'http://localhost:8080', NOW);
  assert.deepEqual(out.map(x => x.source), ['https://a.example/1.png', 'https://a.example/2.png']);
});

// The stored half: what a page can make recordOpened write (a page-API open names its own source and name).
const storedLedger = async (seed, fn) => {
  const { installChromeStub } = await import('../../helpers/chromeStub.js');
  const { recordOpened, loadLedger, LEDGER_KEY } = await import('../../../src/lib/prefs/ledger.js');
  const stub = installChromeStub({ local: { [LEDGER_KEY]: seed } });
  try { return await fn(recordOpened, loadLedger); } finally { stub.restore(); }
};

test('recordOpened: an over-long source or page is not recorded, and a name is cut to a label', async () => {
  await storedLedger([], async (recordOpened, loadLedger) => {
    const page = 'https://evil.example/p';
    assert.equal(await recordOpened({ source: `https://evil.example/${'a'.repeat(9000)}`, resource: page, name: 'x' }), null);
    assert.equal(await recordOpened({ source: 'https://evil.example/i.png', resource: `${page}?${'a'.repeat(9000)}`, name: 'x' }), null);
    assert.deepEqual(await loadLedger(), []);
    const rec = await recordOpened({ source: 'https://evil.example/i.png', resource: page, name: 'n'.repeat(5000) });
    assert.equal(rec.name.length, 256);
    assert.equal((await loadLedger()).length, 1);
  });
});

test('recordOpened: a full ledger drops the opening site\'s own oldest, never another site\'s', async () => {
  const other = Array.from({ length: 300 }, (_, i) => e({ source: `https://a.example/${i}.png`, resource: 'https://a.example/p' }));
  const own = Array.from({ length: 200 }, (_, i) => e({ source: `https://evil.example/${i}.png`, resource: 'https://evil.example/p' }));
  await storedLedger([...own, ...other], async (recordOpened, loadLedger) => {
    for (let i = 0; i < 40; i++) await recordOpened({ source: `https://evil.example/new${i}.png`, resource: 'https://evil.example/q', name: 'x' });
    const after = await loadLedger();
    assert.equal(after.length, 500);
    assert.equal(after.filter((x) => x.resource === 'https://a.example/p').length, 300);
    assert.equal(after[0].source, 'https://evil.example/new39.png');
  });
});
