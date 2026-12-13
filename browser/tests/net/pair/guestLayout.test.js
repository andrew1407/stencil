// What a guest's layout may leave in the host's local store (js/net/pair/entries.js storeBacking): the
// export subset with whitelisted lines, and nothing at all from a layout that is not an object (§9).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { PairHostStore } from '../../../js/net/pair/host/store.js';
import { storeBacking } from '../../../js/net/pair/entries.js';

const rig = () => {
  const saved = new Map([['p1', { meta: { id: 'p1', name: 'One', createdAt: 1 },
    payload: { layout: { imageWidth: 4, imageHeight: 3, lines: [{ points: [{ x: 1, y: 1 }] }], zoom: 2 } } }]]);
  const app = { activeProjectId: 'open', storage: { store: {
    get: (id) => saved.get(id), getMeta: (id) => saved.get(id)?.meta, createId: () => 'new1',
    upsert: (meta, payload) => saved.set(meta.id, { meta, payload }),
  } } };
  // A picture is stored off-turn, unawaited by the wire: `written()` is every such write so far, done.
  const backing = storeBacking(app);
  const writes = [];
  backing.fileWritten = ((write) => (...args) => { const done = write(...args); writes.push(done); return done; })(backing.fileWritten);
  const store = new PairHostStore({ backing });
  store.share({ record: { id: 'p1', name: 'One', createdAt: 1, updatedAt: 1 }, layout: saved.get('p1').payload.layout });
  return { store, saved, layoutOf: (id) => saved.get(id).payload.layout, written: () => Promise.all(writes) };
};

test('a guest layout that is not an object changes nothing the host stored', () => {
  for (const layout of ['a string', [1, 2], 7, true]) {
    const { store, layoutOf } = rig();
    assert.ok(store.update('p1', { version: 0, layout }, { guest: true }).record, 'the wire takes it as opaque JSON');
    assert.deepEqual(layoutOf('p1'), { imageWidth: 4, imageHeight: 3, lines: [{ points: [{ x: 1, y: 1 }] }], zoom: 2 });
  }
});

test('a guest layout lands as the export subset: unknown and session keys dropped, lines rebuilt', () => {
  const { store, layoutOf } = rig();
  const hostile = { imageWidth: 4, imageHeight: 3, imageFilter: 'bw', zoom: 99, imageSource: 'http://192.168.0.1/', extra: { deep: 1 },
    lines: [{ points: [{ x: 2, y: 2, evil: 1 }], color: '#f00', __proto__: { polluted: 1 }, onload: 'x' }, 'not a line', null] };
  assert.ok(store.update('p1', { version: 0, layout: hostile }, { guest: true }).record);
  const got = layoutOf('p1');
  assert.deepEqual(got.lines, [{ points: [{ x: 2, y: 2 }], color: '#f00', locked: false }]);
  assert.equal(got.imageFilter, 'bw');
  assert.equal(got.zoom, 2, 'the host keeps its own view');
  assert.ok(!('extra' in got) && !('imageSource' in got));
});

test('a created project stores the same subset, and a layout without lines keeps the stored ones', () => {
  const { store, layoutOf } = rig();
  const made = store.create({ name: 'Made', layout: { lines: 'nope', bogus: 1 } }, { guest: true }).record;
  assert.deepEqual(layoutOf(made.id), { lines: [], imageBaseName: 'Made' });
  assert.ok(store.update('p1', { version: 0, layout: { imageWidth: 4, imageHeight: 3, rotationQuarters: 1 } }, { guest: true }).record);
  assert.deepEqual(layoutOf('p1').lines, [{ points: [{ x: 1, y: 1 }] }]);
  assert.equal(layoutOf('p1').rotationQuarters, 1);
});

// The picture's bytes are read off-turn before they are stored: what happened meanwhile wins.
test('a picture stored after a rename keeps the new name, and a project removed meanwhile stays removed', async () => {
  const { store, saved, written } = rig();
  await store.putFile('p1', 'original', new Uint8Array([1, 2, 3]), { ext: 'png', w: 4, h: 3, guest: true });
  assert.ok(store.update('p1', { version: 1, name: 'Renamed' }, { guest: true }).record);
  await written();
  assert.equal(saved.get('p1').meta.name, 'Renamed');
  assert.match(saved.get('p1').payload.image, /^data:image\/png;base64,/);

  const gone = rig();
  await gone.store.putFile('p1', 'original', new Uint8Array([1, 2, 3]), { ext: 'png', w: 4, h: 3, guest: true });
  gone.saved.delete('p1');
  await gone.written();
  assert.equal(gone.saved.has('p1'), false, 'the late write does not bring it back');
});
