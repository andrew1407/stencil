// The voice visual's canvas (ui/dust/voiceCanvas.js): the orb's goes under the mic's tile, in the tile's row made
// its own stacking layer for as long as it stays, and leaves the row as it found it.
import test from 'node:test';
import assert from 'node:assert/strict';
import { mountCanvas, unmountCanvas, placeCanvas } from '../../../js/ui/dust/voiceCanvas.js';

const fakeCanvas = () => {
  const c = { style: {}, attrs: {}, parentElement: null, setAttribute(k, v) { this.attrs[k] = v; },
    getBoundingClientRect: () => ({ left: 10, top: 20 }), remove() { this.parentElement = null; } };
  return c;
};

test('the orb paints under the tile, its row a stacking layer only while it holds it', () => {
  const was = globalThis.document;
  globalThis.document = { createElement: () => fakeCanvas(), body: { appendChild() { throw new Error('not above'); } } };
  try {
    const kids = [];
    const row = { style: { isolation: '' }, firstChild: null, insertBefore(c) { kids.unshift(c); c.parentElement = row; } };
    const tile = { parentElement: row };
    const canvas = mountCanvas(tile, true);
    assert.equal(kids[0], canvas, 'first in the tile\'s row');
    assert.equal(canvas.style.zIndex, '-1');
    assert.equal(canvas.style.position, 'absolute');
    assert.equal(row.style.isolation, 'isolate');
    placeCanvas(canvas, 40, 60);
    assert.equal(canvas.style.transform, 'translate(30px, 40px)', 'moved by the gap to where it must stand');
    unmountCanvas(canvas, tile);
    assert.equal(row.style.isolation, '', 'the row\'s own isolation back');
    assert.equal(canvas.parentElement, null);
  } finally { globalThis.document = was; }
});
