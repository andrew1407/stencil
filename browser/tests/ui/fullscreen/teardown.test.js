// What the fullscreen hover wiring takes it gives back (js/ui/fullscreen/zones.js, panels.js): dispose leaves every
// band, panel, resizer and chat with the listeners it had before, the chat's observer disconnected; a panel's exit
// timer is cleared by the settle that takes it over.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';
import { wireFsZones } from '../../../js/ui/fullscreen/zones.js';

const IDS = ['fs-top-trigger', 'fs-right-trigger', 'fs-left-trigger', 'fs-bottom-trigger',
  'fs-controls-panel', 'fs-points-panel', 'fs-panel-resizer'];
const count = (el) => Object.values(el.listeners).reduce((n, a) => n + a.length, 0);

// Every observer made, and how many are still connected.
const installObservers = (t) => {
  const made = [];
  globalThis.MutationObserver = class {
    constructor() { this.live = false; made.push(this); }
    observe() { this.live = true; }
    disconnect() { this.live = false; }
  };
  t.after(() => { delete globalThis.MutationObserver; });
  return () => made.filter((o) => o.live).length;
};

test('dispose removes every listener the zones added and disconnects the chat observer', (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  const live = installObservers(t);
  const chat = createStubElement('stencil-chat-panel');
  const el = (id) => doc.getElementById(id);
  const nodes = [...IDS.map(el), chat, doc];
  const panels = createFsPanels({ fsControlsPanel: el('fs-controls-panel'), fsPointsPanel: el('fs-points-panel'),
    showPoints: () => {}, dust: () => false });
  const before = nodes.map(count);
  const { dispose } = wireFsZones({ el, panels, chat, dust: () => false });
  assert.ok(nodes.some((n, i) => count(n) > before[i]), 'the zones listen');
  assert.equal(live(), 1, 'the chat is observed');
  el('fs-panel-resizer').dispatch('mousedown', { clientX: 900, preventDefault() {} });   // a drag in flight
  dispose();
  assert.deepEqual(nodes.map(count), before, 'every node back to the listeners it had');
  assert.equal(live(), 0, 'the observer disconnected');
  dispose();
  assert.deepEqual(nodes.map(count), before, 'a second dispose removes nothing more');
});

test('a re-wire after dispose adds one set of listeners, never two', (t) => {
  const doc = installDom({ autoCreateById: true });
  t.after(() => doc.restore());
  const el = (id) => doc.getElementById(id);
  const panels = createFsPanels({ fsControlsPanel: el('fs-controls-panel'), fsPointsPanel: el('fs-points-panel'),
    showPoints: () => {}, dust: () => false });
  const band = el('fs-top-trigger');
  wireFsZones({ el, panels, chat: null }).dispose();
  const once = wireFsZones({ el, panels, chat: null });
  const wired = count(band);
  once.dispose();
  wireFsZones({ el, panels, chat: null });
  assert.equal(count(band), wired);
});

test('settle clears a panel exit timer still pending, so no timer outlives the mode', (t) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });   // first: the count wraps the mocked clock
  const pending = new Set();
  const { setTimeout: set, clearTimeout: clear } = globalThis;
  globalThis.setTimeout = (fn, ms) => { const id = set(() => { pending.delete(id); fn(); }, ms); pending.add(id); return id; };
  globalThis.clearTimeout = (id) => { pending.delete(id); clear(id); };
  t.after(() => { for (const id of pending) clear(id); globalThis.setTimeout = set; globalThis.clearTimeout = clear; });
  const strip = doc.getElementById('fs-controls-panel');
  const panels = createFsPanels({ fsControlsPanel: strip, fsPointsPanel: doc.getElementById('fs-points-panel'),
    showPoints: () => {}, dust: () => true });
  panels.showControlsPanel();
  panels.hideControlsPanel();
  t.mock.timers.tick(400);   // the grace: the out-flight's own timer starts
  assert.ok(pending.size > 0, 'the exit is timed');
  panels.reset();
  assert.equal(pending.size, 0, 'reset cleared every timer it had started');
  assert.ok(!strip.classList.contains('fs-panel-visible'));
});
