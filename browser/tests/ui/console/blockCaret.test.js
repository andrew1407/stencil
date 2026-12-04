// The skinned console caret (js/ui/console/blockCaret.js): one cell at the insertion point, whole at the
// field's left edge and in an empty field, and every listener it adds gone again on detach.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { attachBlockCaret, caretCell } from '../../../js/ui/console/blockCaret.js';

const mono = (s) => s.length * 8;

test('the cell starts at the text before the caret and spans the letter under it', () => {
  assert.deepEqual(caretCell('Help', 0, mono), { x: 0, w: 8, under: 'H' }, 'at the start: whole, from x 0');
  assert.deepEqual(caretCell('Help', 4, mono), { x: 32, w: 8, under: '' }, 'past the end: an empty cell');
  assert.deepEqual(caretCell('', null, mono), { x: 0, w: 8, under: '' }, 'an empty field still has a cell');
  assert.deepEqual(caretCell('a b', 1, mono, 2), { x: 10, w: 10, under: ' ' }, 'letter spacing widens both');
  assert.deepEqual(caretCell('ab', 9, mono), { x: 16, w: 8, under: '' }, 'an out-of-range caret clamps to the end');
});

test('the caret follows its field and detaching removes every listener it added', () => {
  const frames = [];
  globalThis.requestAnimationFrame = (fn) => { frames.push(fn); return frames.length; };
  globalThis.cancelAnimationFrame = () => {};
  globalThis.getComputedStyle = () => ({ font: '13px monospace', fontSize: '13px', letterSpacing: 'normal', paddingLeft: '0px' });
  try {
    const input = createStubElement('input');
    Object.assign(input, { value: 'ab', placeholder: '/help', selectionStart: 1, offsetLeft: 4, offsetTop: 0, offsetHeight: 16, scrollLeft: 0 });
    const caret = createStubElement('span');
    const doc = { activeElement: input, createElement: () => ({ getContext: () => null }), documentElement: { hasAttribute: () => true } };
    const before = Object.values(input.listeners).reduce((n, a) => n + a.length, 0);
    const detach = attachBlockCaret(input, caret, doc);
    frames.shift()();
    assert.equal(caret.style.transform.startsWith('translate(12px'), true, 'one 8px letter in, past the 4px offset');
    assert.equal(caret.textContent, 'b', 'the letter under the caret is reprinted in it');
    assert.equal(caret.hidden, false);
    detach();
    assert.equal(Object.values(input.listeners).reduce((n, a) => n + a.length, 0), before, 'listeners back to baseline');
    assert.equal(caret.hidden, true);
  } finally {
    delete globalThis.requestAnimationFrame;
    delete globalThis.cancelAnimationFrame;
    delete globalThis.getComputedStyle;
  }
});

test('without a skin nothing is measured or restyled; under one, the font is written once and the watcher goes on detach', () => {
  const frames = [];
  let styled = 0, watching = 0;
  let skinned = false;
  globalThis.requestAnimationFrame = (fn) => { frames.push(fn); return frames.length; };
  globalThis.cancelAnimationFrame = () => {};
  globalThis.getComputedStyle = () => { styled++; return { font: '13px monospace', fontSize: '13px', letterSpacing: '1px', paddingLeft: '0px' }; };
  globalThis.MutationObserver = class { constructor(fn) { this.fn = fn; } observe() { watching++; skinChanged = this.fn; } disconnect() { watching--; } };
  let skinChanged = null;
  try {
    const input = createStubElement('input');
    Object.assign(input, { value: 'ab', placeholder: '', selectionStart: 1, offsetLeft: 0, offsetTop: 0, offsetHeight: 16, scrollLeft: 0 });
    const caret = createStubElement('span');
    const writes = [];
    caret.style = new Proxy({}, { set: (t, k, v) => { writes.push(k); t[k] = v; return true; } });
    const doc = { activeElement: input, createElement: () => ({ getContext: () => null }), documentElement: { hasAttribute: () => skinned } };
    const detach = attachBlockCaret(input, caret, doc);
    frames.shift()();
    input.dispatch('keyup');
    frames.shift()();
    assert.deepEqual([styled, writes.length, caret.hidden], [0, 0, true], 'the original look pays for no caret');
    skinned = true;
    skinChanged();
    frames.shift()();
    assert.equal(caret.hidden, false, 'a skin arriving places it without a keystroke');
    input.dispatch('keyup');
    frames.shift()();
    assert.deepEqual(writes.filter((k) => k === 'font' || k === 'letterSpacing'), ['font', 'letterSpacing'], 'an unchanged font is not written again');
    assert.equal(writes.filter((k) => k === 'transform').length, 2);
    detach();
    assert.equal(watching, 0);
  } finally {
    for (const k of ['requestAnimationFrame', 'cancelAnimationFrame', 'getComputedStyle', 'MutationObserver']) delete globalThis[k];
  }
});
