// The quota ladder's order (js/core/storage/quotaWriter.js): at each image quality the cheapest
// loss comes first — the source's data-URL text, then expired projects, then the oldest OTHER
// project, one at a time — and only then a harder JPEG; lines-only is the last rung.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

installDom({ createElement: (tag) => (tag === 'canvas'
  ? { width: 0, height: 0, getContext: () => ({ drawImage() {} }), toDataURL: (type, q) => `jpeg@${q}` }
  : createStubElement(tag)) });
const { quotaRungs, upsertWithQuota } = await import('../../../js/core/storage/quotaWriter.js');

const quota = () => Object.assign(new Error('quota'), { name: 'QuotaExceededError' });
const rig = ({ others = ['newest', 'older', 'oldest'], accept = () => false } = {}) => {
  const log = [];
  const rows = others.map((id, i) => ({ id, updatedAt: 100 - i }));
  const io = {
    activeId: 'p1', showImageMissingBanner: (on) => log.push(`banner ${on}`),
    app: { originalImage: { width: 2, height: 2 }, showSaveStatus: (text) => log.push(`status ${text}`), tabs: { projectsChanged: () => log.push('told tabs') } },
    store: {
      list: () => [{ id: 'p1', updatedAt: 0 }, ...rows].sort((a, b) => b.updatedAt - a.updatedAt),
      sweepExpired: () => log.push('sweep'),
      remove: (id) => { log.push(`evict ${id}`); rows.splice(rows.findIndex((r) => r.id === id), 1); },
      upsert: (meta, payload) => {
        log.push(`try ${payload.image ?? 'no image'}`);
        if (!accept(meta, payload)) throw quota();
      },
    },
  };
  return { io, log };
};
const META = { id: 'p1', name: 'p1' };

test('the whole ladder, in order, when nothing ever fits', (t) => {
  t.mock.method(console, 'warn', () => {});
  const { io, log } = rig({ others: ['newer', 'oldest'] });
  assert.equal(upsertWithQuota(io, META, { image: 'orig', layout: {} }), null);
  const perQuality = (img) => [`try ${img}`, 'sweep', `try ${img}`];
  assert.deepEqual(log, [
    'try orig', 'sweep', 'try orig', 'evict oldest', 'told tabs', 'try orig', 'evict newer', 'told tabs', 'try orig',
    ...perQuality('jpeg@0.85'), ...perQuality('jpeg@0.65'), ...perQuality('jpeg@0.45'), ...perQuality('jpeg@0.25'),
    'try no image', 'status Save failed (storage full)',
  ]);
  assert.ok(!log.includes('evict p1'), 'the project being saved is never evicted');
});

test('the first rung that fits ends the ladder: nothing is evicted when the sweep made room', () => {
  let tries = 0;
  const { io, log } = rig({ accept: () => ++tries === 2 });
  const rungs = upsertWithQuota(io, META, { image: 'orig', layout: {} });
  assert.deepEqual(log, ['try orig', 'sweep', 'try orig', 'status Saved', 'banner false']);
  assert.ok(rungs, 'the ladder is handed back where it stopped, for a late quota failure');
  assert.equal(rungs.next().value.payload.image, 'orig', 'which resumes with the next eviction, not a second sweep');
  assert.deepEqual(log.slice(-2), ['evict oldest', 'told tabs']);
});

test('a compressed rung says so, lines-only raises the banner, and another error is not swallowed', (t) => {
  t.mock.method(console, 'warn', () => {});
  const jpeg = rig({ others: [], accept: (meta, payload) => payload.image === 'jpeg@0.65' });
  upsertWithQuota(jpeg.io, META, { image: 'orig', layout: {} });
  assert.deepEqual(jpeg.log.slice(-2), ['status Saved (compressed 65%)', 'banner false']);
  const bare = rig({ others: [], accept: (meta, payload) => payload.image === null });
  assert.equal(upsertWithQuota(bare.io, META, { image: 'orig', layout: {} }), null);
  assert.deepEqual(bare.log.slice(-2), ['status Lines saved — image too large for browser storage', 'banner true']);
  const broken = rig();
  broken.io.store.upsert = () => { throw new TypeError('not a quota error'); };
  assert.throws(() => upsertWithQuota(broken.io, META, { image: 'orig', layout: {} }), TypeError);
  assert.deepEqual(broken.log, [], 'nothing is swept or evicted for it');
});

test('a project with no picture walks one quality only, and every rung but the last keeps the image', () => {
  const { io } = rig({ others: [] });
  const rungs = [...quotaRungs(io, META, { image: null, layout: {} })];
  assert.deepEqual(rungs.map((r) => [r.payload.image, !!r.linesOnly, r.meta.hasImage]).at(-1), [null, true, false]);
  const withImage = [...quotaRungs(rig({ others: [] }).io, META, { image: 'orig', layout: {} })];
  assert.ok(withImage.slice(0, -1).every((r) => r.payload.image && r.meta.hasImage && !r.linesOnly));
});
