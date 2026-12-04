// Ctrl/⌘ tapped twice pins the coordinate readout (js/ui/tip/coordLatch.js, wired by
// js/ui/bindings/keys/coordLatch.js); holding still shows it as before. Desktop twin: HoverTipLatch.cpp.
import test from 'node:test';
import assert from 'node:assert';
import { createCoordLatch } from '../../../js/ui/tip/coordLatch.js';
import { wireCoordLatch } from '../../../js/ui/bindings/keys/coordLatch.js';
import { decideHover } from '../../../js/ui/tip/tooltipHover.js';

test('two taps inside the window pin it; the next press lets go and counts no tap', () => {
  const l = createCoordLatch(300);
  assert.equal(l.press('Meta', 0), null);
  assert.equal(l.press('Meta', 200), 'on');
  assert.equal(l.on, true);
  assert.equal(l.press('Meta', 5000), 'off');
  assert.equal(l.press('Meta', 5100), null, 'the letting-go press is no first tap');
  assert.equal(l.on, false);
  assert.equal(l.press('Meta', 6000), null);
  assert.equal(l.press('Meta', 6400), null, 'too slow');
  assert.equal(l.press('Control', 6500), null, 'another key starts over');
  l.chord();
  assert.equal(l.press('Control', 6600), null, 'a chord voids the first tap');
  assert.equal(l.press('Control', 6700), 'on');
  assert.equal(l.drop(), true);
  assert.equal(l.drop(), false);
});

const rig = (over = {}) => {
  const on = {};
  const add = (box) => (type, fn) => { (on[`${box}:${type}`] ??= []).push(fn); };
  const fire = (key, e = {}) => (on[key] ?? []).forEach((fn) => fn(e));
  let hides = 0;
  const refreshes = [];
  const app = {
    mouseOverCanvas: true, image: {},
    tooltip: { coordLatch: createCoordLatch(300), hide: () => { hides++; }, refresh: (...a) => refreshes.push(a) },
    canvas: { addEventListener: add('canvas') },
    ...over,
  };
  wireCoordLatch(app, { addEventListener: add('doc') }, { addEventListener: add('win') });
  const key = (k, timeStamp, more = {}) => fire('doc:keydown', { key: k, timeStamp, repeat: false, ...more });
  return { app, fire, key, hides: () => hides, refreshes };
};

test('a double tap over the canvas pins; one elsewhere, a repeat or a chord does not', () => {
  const rigged = rig();
  const { app, key } = rigged;
  key('Meta', 0);
  key('Meta', 10, { repeat: true });
  key('Meta', 100);
  assert.equal(app.tooltip.coordLatch.on, true);
  assert.equal(rigged.refreshes.length, 1, 'the pinning press shows it at once');
  assert.equal(rigged.refreshes[0][1], undefined, 'immediate, the refresh default');
  const off = rig({ mouseOverCanvas: false });
  off.key('Control', 0);
  off.key('Control', 100);
  assert.equal(off.app.tooltip.coordLatch.on, false, 'not over the canvas');
  const chord = rig();
  chord.key('Meta', 0);
  chord.key('c', 20);
  chord.key('Meta', 100);
  assert.equal(chord.app.tooltip.coordLatch.on, false, 'Cmd+C then Cmd');
  const click = rig();
  click.key('Control', 0);
  click.fire('doc:pointerdown');
  click.key('Control', 100);
  assert.equal(click.app.tooltip.coordLatch.on, false, 'Ctrl+click then Ctrl');
});

test('a context menu, Escape, a blur or leaving the canvas lets go and hides it', () => {
  for (const leave of ['doc:contextmenu', 'escape', 'win:blur', 'canvas:mouseleave']) {
    const { app, fire, key, hides } = rig();
    key('Meta', 0);
    key('Meta', 100);
    if (leave === 'escape') key('Escape', 500); else fire(leave);
    assert.equal(app.tooltip.coordLatch.on, false, leave);
    assert.equal(hides(), 1, leave);
  }
});

test('pinned, the readout answers with no key held; Shift and Alt keep their meaning', () => {
  const shows = [];
  const tip = {
    coordLatch: createCoordLatch(300),
    app: { compareShowsPoint: () => true, findNearestPoint: () => null, findLineAt: () => -1 },
    scheduleShow: (k) => shows.push(k),
    hide: () => shows.push('hide'),
  };
  const none = { ctrlKey: false, metaKey: false, shiftKey: false, altKey: false };
  decideHover(tip, 0, 0, 5, 5, none);
  tip.coordLatch.press('Meta', 0);
  tip.coordLatch.press('Meta', 50);
  decideHover(tip, 0, 0, 5, 5, none);
  decideHover(tip, 0, 0, 5, 5, { ...none, altKey: true });
  decideHover(tip, 0, 0, 5, 5, { ...none, shiftKey: true });
  decideHover(tip, 0, 0, 5, 5, { ...none, metaKey: true });
  assert.deepEqual(shows, ['hide', 'coords', 'hide', 'hide', 'coords']);
});

test('pinned, the pointer off the picture itself lets go; a held key still answers there', () => {
  const shows = [];
  const tip = {
    coordLatch: createCoordLatch(300),
    app: { image: { width: 100, height: 50 }, compareShowsPoint: () => true, findNearestPoint: () => null, findLineAt: () => -1 },
    scheduleShow: (k) => shows.push(k),
    hide: () => shows.push('hide'),
  };
  const none = { ctrlKey: false, metaKey: false, shiftKey: false, altKey: false };
  tip.coordLatch.press('Meta', 0);
  tip.coordLatch.press('Meta', 50);
  decideHover(tip, 0, 0, 100, 50, none);
  assert.equal(tip.coordLatch.on, true, 'the far corner is still on the picture');
  decideHover(tip, 0, 0, 101, 20, none);
  assert.equal(tip.coordLatch.on, false);
  decideHover(tip, 0, 0, 20, 20, none);
  decideHover(tip, 0, 0, 120, 20, { ...none, ctrlKey: true });
  assert.deepEqual(shows, ['coords', 'hide', 'hide', 'coords']);
});

test('a blur hides even a readout up for a held key, whose keyup never comes', () => {
  const { app, fire, hides } = rig();
  fire('win:blur');
  assert.equal(hides(), 1);
  assert.equal(app.tooltip.coordLatch.on, false);
});
