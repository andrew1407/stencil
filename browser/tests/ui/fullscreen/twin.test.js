// A hidden toolbar control's stand-in in the fullscreen strip (js/ui/fullscreen/twin.js): a popover or a list it
// opens is placed at the copy, the copy hands the live icon its popover gestures, and a copied dropdown face opens
// the live list.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { onScreenTwin, pathIn, follow, relayPopoverGestures, relayDropdowns } from '../../../js/ui/fullscreen/twin.js';

const box = (w) => () => ({ left: 0, top: 0, right: w, bottom: w, width: w, height: w });
// Two parallel toolbars: `.controls` > group > [icon#id, face]; the live one measures 0×0 (hidden).
const toolbar = (size) => {
  const root = createStubElement('div', { getBoundingClientRect: box(size) });
  const group = createStubElement('div');
  const iconBtn = createStubElement('button', { id: 'chat-btn', getBoundingClientRect: box(size) });
  const face = createStubElement('button', { getBoundingClientRect: box(size) });
  root.appendChild(group);
  group.append(iconBtn, face);
  root.querySelector = (sel) => (sel === '[id="chat-btn"]' ? iconBtn : null);
  root.querySelectorAll = (sel) => (sel === '.accent-dd-trigger' ? [face] : []);
  return { root, iconBtn, face };
};
const setup = (t) => {
  const live = toolbar(0), copy = toolbar(30);
  const doc = installDom({}, {});
  doc.querySelector = (sel) => (sel === '#fs-controls-panel .controls' ? copy.root
    : sel === '#controls-body .controls' ? live.root : null);
  t.after(() => doc.restore());
  return { live, copy };
};

test('a hidden live control is placed at its copy: by id, else by its place in the toolbar', (t) => {
  const { live, copy } = setup(t);
  assert.equal(onScreenTwin(live.iconBtn), copy.iconBtn);
  assert.equal(onScreenTwin(live.face), copy.face);
  assert.deepEqual(pathIn(live.root, live.face), [0, 1]);
  assert.equal(follow(copy.root, [0, 1]), copy.face);
  assert.equal(follow(copy.root, null), null);
});

test('a control on screen, or one with no shown copy, stands for itself', (t) => {
  const { live, copy } = setup(t);
  assert.equal(onScreenTwin(copy.iconBtn), copy.iconBtn, 'the copy measures, so it is its own anchor');
  copy.iconBtn.getBoundingClientRect = box(0);
  assert.equal(onScreenTwin(live.iconBtn), live.iconBtn, 'a copy that measures nothing anchors nothing');
  assert.equal(onScreenTwin(null), null);
});

test('the copy hands the live icon its popover gestures; a disabled icon opens nothing', () => {
  const calls = [];
  const g = Object.fromEntries(['dblclick', 'contextmenu', 'pressStart', 'pressMove', 'pressEnd', 'altHover']
    .map((k) => [k, (...a) => calls.push([k, ...a])]));
  const live = createStubElement('button');
  live.__stencilGestures = g;
  const copy = createStubElement('button');
  relayPopoverGestures(copy, live);
  let prevented = 0;
  copy.dispatch('dblclick', { preventDefault: () => { prevented++; } });
  copy.dispatch('contextmenu', { preventDefault: () => { prevented++; } });
  copy.dispatch('pointerdown', { clientX: 4, clientY: 5, pointerType: 'touch' });
  copy.dispatch('pointerup');
  copy.dispatch('mouseenter', { altKey: true });
  assert.equal(prevented, 2, 'no native double-click selection, no browser menu');
  assert.deepEqual(calls.map((c) => c[0]), ['dblclick', 'contextmenu', 'pressStart', 'pressEnd', 'altHover']);
  assert.deepEqual(calls[2][1], { x: 4, y: 5, touch: true }, 'a touch press arms the long press');
  live.disabled = true;
  copy.dispatch('dblclick', { preventDefault: () => {} });
  assert.equal(calls.length, 5);
});

test('a copied dropdown face opens the live list, and a press on an open one only closes it', () => {
  const live = toolbar(0), copy = toolbar(30);
  let clicks = 0;
  live.face.click = () => { clicks++; };
  relayDropdowns(copy.root, live.root);
  copy.face.dispatch('pointerdown');
  copy.face.dispatch('click', { preventDefault: () => {} });
  assert.equal(clicks, 1);
  live.face.setAttribute('aria-expanded', 'true');
  copy.face.dispatch('pointerdown');
  copy.face.dispatch('click', { preventDefault: () => {} });
  assert.equal(clicks, 1, 'the outside-press close already ran; no reopen');
});
