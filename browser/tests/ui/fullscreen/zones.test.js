// The fullscreen hover groups (js/ui/fullscreen/zones.js): an edge band reveals its panel once; a chat pinned beside
// the list keeps it up without ever revealing it, and only the pointer leaving both lets it go; an unpinned chat
// docked at an edge comes and goes with that edge's panel, and alone at the left and bottom edges.
import test from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';
import { createFsPanels } from '../../../js/ui/fullscreen/panels.js';
import { wireFsZones } from '../../../js/ui/fullscreen/zones.js';
import { FOLD_DUST_OUT_MS } from '../../../js/ui/motion.js';

const GRACE_MS = 400;
// The grace, then the out-flight on the motion clock (motionMs may stretch FOLD_DUST_OUT_MS).
const settle = (t) => { t.mock.timers.tick(GRACE_MS); t.mock.timers.tick(FOLD_DUST_OUT_MS * 4); };

const setup = (t, side, { unpinned = false } = {}) => {
  const doc = installDom({ autoCreateById: true });
  doc.getElementById('fs-selection-panel').style.display = 'none';
  t.after(() => doc.restore());
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const chat = createStubElement('stencil-chat-panel');
  chat.classList.add('chat-open', `chat-dock-${side}`, ...(unpinned ? ['chat-fs-autohide'] : []));
  const dusted = [];
  const flights = [];
  const dust = (panel, dock, hiding, inMs, landed, pointer, outer) => {
    dusted.push([panel === chat ? 'chat' : panel.id, dock, hiding]);
    flights.push({ id: panel === chat ? 'chat' : panel.id, inMs, outer });
    return true;
  };
  const panels = createFsPanels({
    fsControlsPanel: doc.getElementById('fs-controls-panel'), fsPointsPanel: doc.getElementById('fs-points-panel'),
    showPoints: () => {}, dust,
  });
  wireFsZones({ el: (id) => doc.getElementById(id), panels, chat, dust });
  const el = (id) => doc.getElementById(id);
  const up = (node) => node.classList.contains('fs-panel-visible');
  return { el, chat, up, dusted, flights };
};

test('a pinned chat beside the list holds it up once revealed, and never reveals it', (t) => {
  const { el, chat, up, dusted } = setup(t, 'right');
  chat.dispatch('mouseenter');
  chat.dispatch('mouseleave');
  settle(t);
  assert.ok(!up(el('fs-points-panel')), 'hovering the chat alone brings nothing in');
  el('fs-right-trigger').dispatch('mouseenter');
  el('fs-right-trigger').dispatch('mouseleave');
  el('fs-points-panel').dispatch('mouseenter');
  el('fs-points-panel').dispatch('mouseleave');
  chat.dispatch('mouseenter');
  settle(t);
  assert.ok(up(el('fs-points-panel')), 'the pointer on the chat keeps the list');
  assert.equal(dusted.filter(([id]) => id === 'fs-points-panel').length, 1, 'it formed once, and only once');
  chat.dispatch('mouseleave');
  settle(t);
  assert.ok(!up(el('fs-points-panel')), 'off both, it goes');
});

test('a pinned chat on top holds the strip the same way', (t) => {
  const { el, chat, up } = setup(t, 'top');
  el('fs-top-trigger').dispatch('mouseenter');
  el('fs-top-trigger').dispatch('mouseleave');
  chat.dispatch('mouseenter');
  settle(t);
  assert.ok(up(el('fs-controls-panel')));
  chat.dispatch('mouseleave');
  settle(t);
  assert.ok(!up(el('fs-controls-panel')));
});

test('an unpinned chat comes in with its edge\'s panel and leaves with it', (t) => {
  const { el, chat, up, dusted } = setup(t, 'right', { unpinned: true });
  el('fs-right-trigger').dispatch('mouseenter');
  assert.ok(up(el('fs-points-panel')) && up(chat), 'the right edge brings the list and the chat');
  assert.deepEqual(dusted.at(-1), ['chat', 'right', false], 'the chat forms past its own edge');
  el('fs-right-trigger').dispatch('mouseleave');
  chat.dispatch('mouseenter');
  settle(t);
  assert.ok(up(el('fs-points-panel')) && up(chat), 'on the chat, both stay');
  chat.dispatch('mouseleave');
  settle(t);
  assert.ok(!up(el('fs-points-panel')) && !up(chat), 'off both, both go');
});

for (const side of ['left', 'bottom']) {
  test(`at the ${side} edge an unpinned chat is the only panel`, (t) => {
    const { el, chat, up } = setup(t, side, { unpinned: true });
    el(`fs-${side}-trigger`).dispatch('mouseenter');
    assert.ok(up(chat), `${side}: its band brings the chat in`);
    assert.ok(!up(el('fs-controls-panel')) && !up(el('fs-points-panel')), `${side}: and nothing else`);
    el(`fs-${side}-trigger`).dispatch('mouseleave');
    settle(t);
    assert.ok(!up(chat), `${side}: it goes once the pointer leaves`);
  });
}

test('a panel away or leaving is never under the pointer: over where it stood, a hover re-formed it', async () => {
  const { readFileSync } = await import('node:fs');
  const read = (p) => readFileSync(new URL(p, import.meta.url), 'utf8');
  assert.match(read('../../../css/components/fullscreen.css'),
    /#fs-controls-panel:is\(:not\(\.fs-panel-visible\), \.fs-panel-leaving\), #fs-points-panel:is\(:not\(\.fs-panel-visible\), \.fs-panel-leaving\) \{ pointer-events: none; \}/);
  assert.match(read('../../../css/components/chat/panel.css'), /stencil-chat-panel\.chat-fs-autohide\.fs-panel-leaving \{ pointer-events: none; \}/);
});

test('a group flies as one block: the same outer box and the edge panel\'s clock for every member', (t) => {
  const { el, chat, flights } = setup(t, 'right', { unpinned: true });
  const list = el('fs-points-panel');
  Object.assign(list, { offsetLeft: 900, offsetTop: 0, offsetWidth: 300, offsetHeight: 800 });
  Object.assign(chat, { offsetLeft: 1200, offsetTop: 0, offsetWidth: 340, offsetHeight: 800 });
  el('fs-right-trigger').dispatch('mouseenter');
  const [a, b] = flights;
  assert.deepEqual([a.id, b.id], ['fs-points-panel', 'chat']);
  assert.deepEqual(a.outer, { left: 890, top: 0, width: 650, height: 800 }, 'the list and its handle with the chat');
  assert.deepEqual(b.outer, a.outer, 'one box, so both leave from the window edge');
  assert.equal(a.inMs, b.inMs, 'one clock');
  el('fs-right-trigger').dispatch('mouseleave');
  settle(t);
  assert.deepEqual(flights.slice(2).map((f) => f.outer), [a.outer, a.outer], 'and they leave as one');
});

test('a panel alone flies past its own edge', (t) => {
  const { el, flights } = setup(t, 'right');
  el('fs-right-trigger').dispatch('mouseenter');
  assert.equal(flights[0].outer, null);
});

test('under a drag every fullscreen edge tracks the pointer: an eased right/left/width trailed the handle', async () => {
  const { readFileSync } = await import('node:fs');
  const css = readFileSync(new URL('../../../css/components/fullscreen.css', import.meta.url), 'utf8');
  assert.match(css, /body:is\(:has\(#fs-panel-resizer\.dragging\), :has\(stencil-chat-panel\.chat-gesturing\)\) :is\(#fs-points-panel, #fs-panel-resizer, #fs-controls-panel, #fs-selection-panel, \.canvas-viewport\) \{ transition: none !important; \}/);
});

test('with the edges turned off no band brings anything in, the chat included', async (t) => {
  const { setFsEdgeReveal } = await import('../../../js/core/settings/fsReveal.js');
  const store = new Map();
  const had = globalThis.localStorage;
  globalThis.localStorage = { getItem: (k) => store.get(k) ?? null, setItem: (k, v) => store.set(k, String(v)), removeItem: (k) => store.delete(k) };
  t.after(() => { setFsEdgeReveal(true); globalThis.localStorage = had; });
  const { el, chat, up } = setup(t, 'right', { unpinned: true });
  setFsEdgeReveal(false);
  for (const side of ['top', 'right', 'left', 'bottom']) el(`fs-${side}-trigger`).dispatch('mouseenter');
  assert.ok(!up(el('fs-controls-panel')) && !up(el('fs-points-panel')) && !up(chat));
});

test('an unpinned chat floated from its edge keeps its arrival: the zone forgets it rather than settling it', (t) => {
  const seen = [];
  const had = globalThis.MutationObserver;
  globalThis.MutationObserver = class { constructor(fn) { seen.push(fn); } observe() {} };
  t.after(() => { globalThis.MutationObserver = had; });
  const { chat } = setup(t, 'right', { unpinned: true });
  const changed = () => seen.forEach((fn) => fn([]));
  changed();
  chat.classList.add('surface-forming');
  chat.classList.remove('chat-dock-right', 'chat-fs-autohide');
  chat.classList.add('chat-dock-float');
  changed();
  assert.ok(chat.classList.contains('surface-forming'), 'the flight out of the old box is not cut');
});

test('a chat docked, moved or gone eases the fullscreen canvas over, but never under a resize drag', async () => {
  const { readFileSync } = await import('node:fs');
  const css = readFileSync(new URL('../../../css/components/fullscreen.css', import.meta.url), 'utf8');
  const rule = css.slice(css.indexOf('body.fullscreen-mode .canvas-viewport {'));
  assert.match(rule.slice(0, rule.indexOf('}')), /transition: inset 0\.51s ease/, 'it snapped across while the chat flew');
});

test('a band over another shown panel is that panel\'s: from inside the strip the right edge brings no list, and back', (t) => {
  const { el, up } = setup(t, 'float');
  const strip = el('fs-controls-panel'), list = el('fs-points-panel');
  strip.getBoundingClientRect = () => ({ left: 0, top: 0, right: 1280, bottom: 220, width: 1280, height: 220 });
  list.getBoundingClientRect = () => ({ left: 860, top: 0, right: 1280, bottom: 800, width: 420, height: 800 });
  el('fs-top-trigger').dispatch('mouseenter', { clientX: 600, clientY: 3 });
  el('fs-top-trigger').dispatch('mouseleave', { clientX: 600, clientY: 40 });
  strip.dispatch('mouseenter', { clientX: 600, clientY: 40 });
  settle(t);
  assert.ok(up(strip));
  strip.dispatch('mouseleave', { clientX: 1276, clientY: 100 });
  el('fs-right-trigger').dispatch('mouseenter', { clientX: 1276, clientY: 100 });
  settle(t);
  assert.ok(!up(list), 'inside the strip, the right band brings no list');
  assert.ok(up(strip), 'and the strip under the pointer stays');
  el('fs-right-trigger').dispatch('mousemove', { clientX: 1276, clientY: 400 });
  settle(t);
  assert.ok(up(list), 'below it, the band reveals the list');
  strip.getBoundingClientRect = () => ({ left: 0, top: 0, right: 1280, bottom: 220, width: 1280, height: 220 });
  el('fs-right-trigger').dispatch('mouseleave', { clientX: 1200, clientY: 400 });
  list.dispatch('mouseenter', { clientX: 1200, clientY: 400 });
  list.dispatch('mouseleave', { clientX: 1200, clientY: 3 });
  el('fs-top-trigger').dispatch('mouseenter', { clientX: 1200, clientY: 3 });
  settle(t);
  assert.ok(up(list), 'inside the list the top band keeps it');
  assert.ok(!up(strip), 'and brings no strip');
});
