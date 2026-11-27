// A guest's new colour on a stored blank asks the host to redraw it (contract §6a): the guest sends
// the colour alone, and the picture the host stores comes from the host's own redraw.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { PairHostStore } from '../../../js/net/pair/host/store.js';

// A PNG's signature and IHDR: all the host reads of its stored blank.
const pngOf = (w, h) => {
  const b = new Uint8Array(33);
  b.set([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52]);
  new DataView(b.buffer).setUint32(16, w);
  new DataView(b.buffer).setUint32(20, h);
  return b;
};

const rig = ({ record = {}, original = pngOf(4, 3) } = {}) => {
  const calls = [];
  const store = new PairHostStore({ backing: { blankRecoloured: (rec, write) => calls.push({ rec, write }) } });
  const rec = store.share({ record: { id: 'b1', name: 'blank', blankColor: '#ffffff', hasImage: true, imageW: 4, imageH: 3, ...record },
    files: original ? { original: { bytes: original, ext: 'png' } } : {} });
  return { store, calls, rec };
};

test('the redraw takes the stored picture\'s own size, never one the record names', () => {
  const { store, calls, rec } = rig({ record: { imageW: 65535, imageH: 65535 } });
  store.update('b1', { version: rec.version, blankColor: '#ff0000' }, { guest: true });
  assert.deepEqual([calls[0].rec.imageW, calls[0].rec.imageH], [4, 3]);
});

test('no redraw without a stored picture, or past the decode cap', () => {
  for (const original of [null, new Uint8Array([1]), pngOf(70000, 70000)]) {
    const { store, calls, rec } = rig({ original });
    store.update('b1', { version: rec.version, blankColor: '#ff0000' }, { guest: true });
    assert.equal(calls.length, 0);
  }
});

test('a guest recolouring a stored blank hands the host a redraw that stores its picture', async () => {
  const { store, calls, rec } = rig();
  const r = store.update('b1', { version: rec.version, blankColor: '#ff0000' }, { guest: true });
  assert.equal(r.record.blankColor, '#ff0000');
  assert.equal(calls.length, 1);
  assert.deepEqual([calls[0].rec.imageW, calls[0].rec.imageH], [4, 3]);
  const before = store.version('b1');
  const wrote = await calls[0].write(new Uint8Array([9, 9]), 4, 3);
  assert.ok(wrote.written);
  assert.equal(store.version('b1'), before + 1);
  assert.deepEqual([...store.getFile('b1', 'original').file.bytes], [9, 9]);
});

test('no redraw for the host, an unchanged colour, or a project that is not a blank', () => {
  const { store, calls, rec } = rig();
  store.update('b1', { version: rec.version, blankColor: '#00ff00' });
  store.update('b1', { version: store.version('b1'), blankColor: '#00ff00' }, { guest: true });
  store.update('b1', { version: store.version('b1'), name: 'renamed' }, { guest: true });
  store.share({ record: { id: 'p1', name: 'photo', hasImage: true } });
  store.update('p1', { version: 0, blankColor: '#123456' }, { guest: true });
  assert.equal(calls.length, 0);
});
