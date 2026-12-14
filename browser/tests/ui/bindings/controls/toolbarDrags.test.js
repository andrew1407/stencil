// Which toolbar icons drag (js/ui/bindings/controls/toolbarDrags.js), over the real toolbar
// markup: the window openers, the chat, the canvas actions, the zoom trio and the three icons whose
// drop opens their list (download, share, make a copy), and no other icon;
// a canvas drop fires rotate, flip, undo and redo as their click does and the eraser's asks as its
// click does, the confirm growing from the drop; the Points / Lines checks drag by their label.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../../helpers/dom.js';
import { StencilToolbar } from '../../../../js/ui/toolbar/toolbar.js';
import { wireToolbarDrags, canvasActs, CANVAS_CLICK_IDS, CANVAS_CHECKS, MENU_DROP_IDS } from '../../../../js/ui/bindings/controls/toolbarDrags.js';
import { windowOpeners } from '../../../../js/ui/drag/modalDrag.js';

const buttonIds = [...StencilToolbar.inner().matchAll(/<button id="([\w-]+)"/g)].map((m) => m[1]);

const barRig = () => {
  const els = new Map(buttonIds.map((id) => [id, createStubElement('button', { id })]));
  return { els, bar: { $: (id) => els.get(id) ?? null } };
};
const app = (calls = []) => ({
  canvas: null, chat: null, zoomPan: {},
  clearAllLines: (opts) => calls.push(['clearAllLines', opts]),
});

test('exactly the window openers, the chat, the canvas actions, the zoom trio and the menu icons drag', () => {
  const { els, bar } = barRig();
  const wired = wireToolbarDrags(app(), bar, {});
  const openers = windowOpeners().map(([id]) => id).filter((id) => els.has(id));
  const expected = [...CANVAS_CLICK_IDS, 'clear-all-lines', 'chat-btn', ...openers, 'zoom-in', 'zoom-out', 'zoom-fit',
    ...MENU_DROP_IDS];
  assert.deepEqual([...MENU_DROP_IDS], ['copy-image', 'save-image', 'share-image', 'copy-project-btn']);
  assert.deepEqual([...wired].sort(), [...expected].sort());
  for (const id of ['projects-btn', 'connect-btn', 'crop-image', 'load-image-btn', 'open-image-btn', 'info-btn']) {
    assert.ok(wired.includes(id), `${id} opens its window where it lands`);
  }
  const dragging = buttonIds.filter((id) => els.get(id).listeners.pointerdown?.length);
  assert.deepEqual(dragging.sort(), [...expected].sort(), 'no other toolbar icon drags');
});

test('every id the wiring names is a toolbar button', () => {
  for (const id of [...CANVAS_CLICK_IDS, 'clear-all-lines', 'chat-btn', 'zoom-in', 'zoom-out', 'zoom-fit', ...MENU_DROP_IDS]) {
    assert.ok(buttonIds.includes(id), id);
  }
});

test('a canvas drop fires rotate, flip, undo and redo as their click, and asks before clearing the lines', () => {
  const { els, bar } = barRig();
  const calls = [];
  for (const id of CANVAS_CLICK_IDS) els.get(id).click = () => calls.push(['click', id]);
  for (const [, act] of canvasActs(app(calls), bar)) act();
  assert.deepEqual(calls, [
    ['click', 'rotate-left'], ['click', 'rotate-right'], ['click', 'flip-horizontal'], ['click', 'undo'], ['click', 'redo'],
    ['clearAllLines', { openAnchor: null }],
  ]);
});

test('the eraser dropped on the canvas opens the confirm at the drop point, never clearing at once', () => {
  const calls = [];
  const clear = canvasActs(app(calls), barRig().bar).find(([id]) => id === 'clear-all-lines')[1];
  clear({ x: 500, y: 300 });
  assert.deepEqual(calls, [['clearAllLines', { openAnchor: { left: 488, top: 288, right: 512, bottom: 312, width: 24, height: 24 } }]]);
});

test('every canvas action carries its preview', () => {
  const { bar } = barRig();
  for (const [id, , show] of canvasActs(app(), bar)) assert.equal(typeof show, 'function', id);
});

test('the drop of a turn or flip plays no orientation flight: the preview already showed it', () => {
  const { els, bar } = barRig();
  const a = app();
  const flights = [];
  a.quarterTurn = () => flights.push('turn');
  els.get('rotate-left').click = () => a.quarterTurn?.();
  canvasActs(a, bar)[0][1]();
  assert.deepEqual(flights, []);
  assert.equal(typeof a.quarterTurn, 'function', 'and the flight is back for the next click');
});

test('the Points and Lines checks drag by their label', () => {
  const { els, bar } = barRig();
  for (const [id] of CANVAS_CHECKS) {
    const label = createStubElement('label');
    els.set(id, createStubElement('input', { id, closest: (sel) => (sel === 'label' ? label : null) }));
    els.get(id).label = label;
  }
  const wired = wireToolbarDrags(app(), bar, {});
  for (const [id] of CANVAS_CHECKS) {
    assert.ok(wired.includes(id), id);
    assert.ok(els.get(id).label.listeners.pointerdown?.length, `${id}'s label takes the press`);
  }
});

test('without a toolbar nothing is wired', () => {
  assert.deepEqual(wireToolbarDrags(app(), null), []);
});
