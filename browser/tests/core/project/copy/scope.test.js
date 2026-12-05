// copyPayload (core/project/copy/scope.js): what each scope carries into the new row.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { copyPayload } from '../../../../js/core/project/copy/scope.js';
import { IMG, LAYOUT, META } from '../../../helpers/projectCopyRig.js';
import { settleCopyOptions } from '../../../../js/core/project/copy/options.js';

const src = () => ({ srcId: 'p1', meta: { ...META, blank: true, blankColor: '#ffffff', address: 'https://srv', remoteId: 'r1' },
  payload: { image: IMG, layout: JSON.parse(JSON.stringify(LAYOUT)) }, remote: null });
const at = { id: 'n1', name: 'Cat-copy', now: 1000 };

test('image: the original alone — no lines, crop, turn, filter or formulas; provenance and blank kept', () => {
  const { meta, payload } = copyPayload(src(), 'image', at);
  assert.equal(payload.image, IMG);
  assert.deepEqual(payload.layout, { lines: [], imageBaseName: 'cat', imageExt: 'png',
    imageSource: LAYOUT.imageSource, imageResource: LAYOUT.imageResource });
  assert.equal(meta.blank, true);
  assert.equal(meta.blankColor, '#ffffff');
  assert.equal(meta.source, META.source);
  assert.equal(meta.lineLengthCm, 0);
  assert.deepEqual([meta.color, meta.description, meta.keywords], ['', '', []]);
});

test('layout: the whole layout, deep-copied; the project meta stays fresh', () => {
  const s = src();
  const { meta, payload } = copyPayload(s, 'layout', at);
  assert.deepEqual(payload.layout, LAYOUT);
  assert.notEqual(payload.layout.lines, s.payload.layout.lines, 'the lines are a copy, not the source array');
  assert.equal(meta.color, '');
  assert.ok(meta.expiresAt > 1000, 'a fresh default expiry');
  assert.equal(meta.imageW, 40);
});

test('project: the layout plus colour, words and expiry settings', () => {
  const { meta } = copyPayload(src(), 'project', at);
  assert.equal(meta.color, '#112233');
  assert.equal(meta.description, 'a cat');
  assert.deepEqual(meta.keywords, ['pet']);
  assert.deepEqual([meta.expiresAt, meta.refreshPeriod, meta.autoRefresh], [0, 'month', false]);
});

test('every scope is a detached, fresh row under the given id and name', () => {
  for (const what of ['image', 'layout', 'project']) {
    const { meta } = copyPayload(src(), what, at);
    assert.deepEqual([meta.id, meta.name, meta.createdAt], ['n1', 'Cat-copy', 1000], what);
    assert.deepEqual([meta.address, meta.remoteId, meta.remoteVersion, meta.fromFile], [null, null, 0, false], what);
  }
});

// settleCopyOptions (core/project/copy/options.js): what a copy request reduces to.
const CASES = [
  ['a plain local copy', { what: 'layout' }, {}, { open: 'none', incognito: false, onServer: false, note: null }],
  ['a server source copies onto its server', { what: 'image' }, { serverSource: true }, { onServer: true, note: null }],
  ['local keeps a server source local', { what: 'image', local: true }, { serverSource: true }, { onServer: false }],
  ['local on a local source changes nothing', { what: 'image', local: true }, {}, { onServer: false, note: null }],
  ['incognito opened here stays', { what: 'project', open: 'here', incognito: true }, {}, { incognito: true, note: null }],
  ['incognito unopened is dropped', { what: 'project', incognito: true }, {},
    { incognito: false, note: 'an incognito copy must be opened — saved it instead' }],
  ['incognito on a server copy is dropped', { what: 'layout', open: 'newtab', incognito: true }, { serverSource: true },
    { incognito: false, onServer: true, note: 'a server copy cannot be incognito — made it on the server' }],
  ['incognito on a local copy of a server source stays', { what: 'layout', open: 'newtab', incognito: true, local: true },
    { serverSource: true }, { incognito: true, onServer: false, note: null }],
];

for (const [name, req, ctx, want] of CASES) {
  test(`settleCopyOptions: ${name}`, () => {
    const got = settleCopyOptions(req, ctx);
    for (const [k, v] of Object.entries(want)) assert.deepEqual(got[k], v, `${name}: ${k}`);
  });
}

test('settleCopyOptions: an unknown scope or open throws', () => {
  assert.throws(() => settleCopyOptions({ what: 'lines' }), /Unknown copy scope "lines"/);
  assert.throws(() => settleCopyOptions({ what: 'image', open: 'window' }), /Unknown copy open "window"/);
});
