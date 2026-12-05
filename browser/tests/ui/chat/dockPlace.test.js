// Placing the chat panel from outside its header (js/ui/chat/{geometry,dockZones}.js and the
// panel surface's openAt in panel/api.js): the float rect's top-left corner on a point inside the
// viewport, the edge zones a drag lays down, and openAt docking or floating the panel as a header
// drag would, a float forming out of the rect it is handed.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';
import { readFileSync } from 'node:fs';
import { dockZoneFor, DOCK_ZONE_BAND } from '../../../js/ui/chat/geometry.js';

const doc = installDom();
const { floatRectAt, DOCK_SIDES, FLOAT_DEFAULT } = await import('../../../js/ui/chat/geometry.js');
const { createDockZones } = await import('../../../js/ui/chat/dockZones.js');
const { createPanelApi } = await import('../../../js/ui/chat/panel/api.js');

test('floatRectAt puts the rect\'s top-left corner on the point, its size kept', () => {
  assert.deepEqual(floatRectAt({ x: 0, y: 0, w: 360, h: 440 }, 640, 300, 1280, 800), { x: 640, y: 300, w: 360, h: 440 });
  assert.deepEqual(floatRectAt(null, 40, 30, 1280, 800), { x: 40, y: 30, w: FLOAT_DEFAULT.w, h: FLOAT_DEFAULT.h });
});

test('floatRectAt shifts the rect left or up to stay inside the viewport near an edge', () => {
  assert.deepEqual(floatRectAt({ w: 360, h: 440 }, 1100, 200, 1280, 800), { x: 920, y: 200, w: 360, h: 440 });
  assert.deepEqual(floatRectAt({ w: 360, h: 440 }, 200, 700, 1280, 800), { x: 200, y: 360, w: 360, h: 440 });
  assert.deepEqual(floatRectAt({ w: 360, h: 440 }, 1279, 799, 1280, 800), { x: 920, y: 360, w: 360, h: 440 });
});

test('the zones: one band per side on <body>, one lit at a time, gone on hide', () => {
  const zones = createDockZones();
  zones.show();
  zones.show();
  assert.equal(doc.body.children.length, 1, 'a second show lays nothing more');
  const layer = doc.body.children[0];
  assert.equal(layer.className, 'chat-dock-zones');
  assert.deepEqual(layer.children.map((z) => z.dataset.side), [...DOCK_SIDES]);
  zones.highlight('top');
  assert.deepEqual(layer.children.filter((z) => z.classList.contains('chat-dock-zone-active')).map((z) => z.dataset.side), ['top']);
  zones.highlight(null);
  assert.ok(!layer.children.some((z) => z.classList.contains('chat-dock-zone-active')));
  zones.hide();
  assert.equal(doc.body.children.length, 0);
  assert.equal(zones.shown, false);
});

const apiRig = (open = false) => {
  const log = [];
  let isOpen = open;
  const api = createPanelApi({
    app: {}, ctrl: () => null, turn: {}, renderAttachments() {}, updateControls() {}, voice: () => null,
    setOpen: (on) => { log.push(['setOpen', on]); isOpen = on; },
    panelIsOpen: () => isOpen,
    adoptLayout: () => log.push('adopt'),
    setDock: (m) => log.push(['setDock', m]),
    floatAt: (x, y) => log.push(['floatAt', x, y]),
    openFrom: (from, run) => { log.push(['from', from]); run(); log.push(['from', null]); },
  });
  return { api, log };
};

test('openAt a side docks there and opens, as the user\'s own layout', () => {
  const { api, log } = apiRig();
  api.openAt('Left');
  assert.deepEqual(log, ['adopt', ['from', null], ['setDock', 'left'], ['setOpen', true], ['from', null]]);
});

test('openAt a point floats the panel there, forming out of the rect it is handed', () => {
  const { api, log } = apiRig();
  const from = { left: 688, top: 408, width: 24, height: 24 };
  api.openAt({ x: 700, y: 420 }, { from });
  assert.deepEqual(log, ['adopt', ['floatAt', 700, 420], ['from', from], ['setDock', 'float'], ['setOpen', true],
    ['from', null]], 'the origin lasts for this entrance only, so the close goes home to the icon');
});

test('openAt on an open panel moves it without opening it again', () => {
  const { api, log } = apiRig(true);
  api.openAt('bottom');
  assert.deepEqual(log, ['adopt', ['from', null], ['setDock', 'bottom'], ['from', null]]);
});

test('openAt refuses what is neither a side nor a point', () => {
  const { api, log } = apiRig();
  assert.throws(() => api.openAt('float'), /Unknown dock side/);
  assert.throws(() => api.openAt({ x: 1 }), /side or a client point/);
  assert.deepEqual(log, []);
});

test('a move re-forms the panel out of the window border it was docked on: a side to a float flies from that edge, not from its icon', async (t) => {
  const { createChatDock } = await import('../../../js/ui/chat/dock.js');
  const { createStubElement } = await import('../../helpers/dom.js');
  const had = globalThis.window;
  globalThis.window = { innerWidth: 1728, innerHeight: 941, addEventListener: () => {}, removeEventListener: () => {}, dispatchEvent: () => true };
  t.after(() => { globalThis.window = had; });
  const host = createStubElement('stencil-chat-panel', {
    getBoundingClientRect: () => ({ left: 1388, top: 0, right: 1728, bottom: 941, width: 340, height: 941 }),
  });
  host.classList.add('chat-open', 'chat-dock-right');
  const at = [];
  const dock = createChatDock({
    host, resizer: createStubElement('div'), header: createStubElement('div'), floatHandles: [],
    playDust: (enter, from) => { at.push(from); return true; }, invalidatePillRects: () => {}, phoneModal: () => false,
  });
  dock.setDock('right');
  dock.setDock('float');
  assert.deepEqual(at.at(-1), { x: 1727, y: 470.5 }, 'the motes gather at the middle of the right window edge, not the band\'s inner side');
});

test('a double-click on the chat\'s resizer gives back its default: a dock\'s band, a float\'s size where it stands', async (t) => {
  const { createChatDock } = await import('../../../js/ui/chat/dock.js');
  const { FLOAT_DEFAULT: DEF } = await import('../../../js/ui/chat/geometry.js');
  const { createStubElement } = await import('../../helpers/dom.js');
  const had = globalThis.window;
  globalThis.window = { innerWidth: 1728, innerHeight: 941, addEventListener: () => {}, removeEventListener: () => {}, dispatchEvent: () => true };
  t.after(() => { globalThis.window = had; });
  const host = createStubElement('stencil-chat-panel', {
    getBoundingClientRect: () => ({ left: 1388, top: 0, right: 1728, bottom: 941, width: 340, height: 941 }),
  });
  host.classList.add('chat-open');
  const resizer = createStubElement('div');
  const dock = createChatDock({
    host, resizer, header: createStubElement('div'), floatHandles: () => [],
    playDust: () => true, invalidatePillRects: () => {}, phoneModal: () => false,
  });
  dock.wireGestures();
  dock.setDock('right');
  host.style.setProperty('--chat-size', '520px');
  resizer.dispatch('dblclick', { preventDefault() {}, stopPropagation() {} });
  assert.equal(host.style.getPropertyValue('--chat-size'), '', 'the stylesheet\'s band again');
  dock.setDock('float');
  host.style.width = '600px';
  resizer.dispatch('dblclick', { preventDefault() {}, stopPropagation() {} });
  assert.equal(host.style.width, `${DEF.w}px`);
  assert.equal(host.style.height, `${DEF.h}px`);
});

test('a click on the placement it already has plays nothing: Float again does not re-form the window', async (t) => {
  const { createChatDock } = await import('../../../js/ui/chat/dock.js');
  const { createStubElement } = await import('../../helpers/dom.js');
  const had = globalThis.window;
  globalThis.window = { innerWidth: 1728, innerHeight: 941, addEventListener: () => {}, removeEventListener: () => {}, dispatchEvent: () => true };
  t.after(() => { globalThis.window = had; });
  const float = createStubElement('button');
  float.dataset.dock = 'float';
  const host = createStubElement('stencil-chat-panel', {
    getBoundingClientRect: () => ({ left: 80, top: 80, right: 440, bottom: 520, width: 360, height: 440 }),
    querySelectorAll: (q) => (q === '.chat-dock-btn' ? [float] : []),
  });
  host.classList.add('chat-open');
  let plays = 0;
  const dock = createChatDock({
    host, resizer: createStubElement('div'), header: createStubElement('div'), floatHandles: () => [],
    playDust: () => { plays++; return true; }, invalidatePillRects: () => {}, phoneModal: () => false,
  });
  dock.setDock('float');
  const before = plays;
  float.dispatch('click');
  assert.equal(plays, before, 'no second entrance');
  assert.equal(dock.mode(), 'float');
});

test('a float docked to a side re-forms out of the middle of that side\'s window edge, never the box it left', async (t) => {
  const { createChatDock } = await import('../../../js/ui/chat/dock.js');
  const { createStubElement } = await import('../../helpers/dom.js');
  const had = globalThis.window;
  globalThis.window = { innerWidth: 1728, innerHeight: 941, addEventListener: () => {}, removeEventListener: () => {}, dispatchEvent: () => true };
  t.after(() => { globalThis.window = had; });
  const host = createStubElement('stencil-chat-panel', {
    getBoundingClientRect: () => ({ left: 80, top: 80, right: 440, bottom: 520, width: 360, height: 440 }),
  });
  host.classList.add('chat-open');
  const at = [];
  const dock = createChatDock({
    host, resizer: createStubElement('div'), header: createStubElement('div'), floatHandles: () => [],
    playDust: (enter, from) => { at.push(from); return true; }, invalidatePillRects: () => {}, phoneModal: () => false,
  });
  dock.setDock('float');
  for (const [side, point] of [['left', { x: 1, y: 470.5 }], ['top', { x: 864, y: 1 }], ['bottom', { x: 864, y: 940 }]]) {
    dock.setDock('float');
    dock.setDock(side);
    assert.deepEqual(at.at(-1), point, `docked ${side}`);
  }
});

test('a float moved by a dropped icon re-forms out of the release point, never its old box', async (t) => {
  const { createChatDock } = await import('../../../js/ui/chat/dock.js');
  const { createStubElement } = await import('../../helpers/dom.js');
  const had = globalThis.window;
  globalThis.window = { innerWidth: 1728, innerHeight: 941, addEventListener: () => {}, removeEventListener: () => {}, dispatchEvent: () => true };
  t.after(() => { globalThis.window = had; });
  const host = createStubElement('stencil-chat-panel', {
    getBoundingClientRect: () => ({ left: 80, top: 80, right: 440, bottom: 520, width: 360, height: 440 }),
  });
  host.classList.add('chat-open');
  const at = [];
  let dropped = null;
  const dock = createChatDock({
    host, resizer: createStubElement('div'), header: createStubElement('div'), floatHandles: () => [],
    playDust: (enter, from) => { at.push(from); return true; }, invalidatePillRects: () => {}, phoneModal: () => false,
    dropOrigin: () => dropped,
  });
  dock.setDock('float');
  dropped = { left: 888, top: 488, width: 24, height: 24 };
  dock.setDock('float');
  assert.deepEqual(at.at(-1), { x: 900, y: 500 });
});

// The dock-zone corpus (common/fixtures/chat/dockZones.json): a dragged window arms every band it overlaps, and of
// two the one nearer the cursor. Desktop twin: desktop/tests/app/drag/dockZoneRule.headless.cpp.
const corpus = JSON.parse(readFileSync(new URL('../../../../common/fixtures/chat/dockZones.json', import.meta.url), 'utf8'));

test('the corpus band is the browser\'s hit band', () => {
  assert.equal(corpus.band, DOCK_ZONE_BAND);
  assert.ok(corpus.cases.length >= 10);
});

for (const c of corpus.cases) {
  test(`dock zone: ${c.name}`, () => {
    assert.equal(dockZoneFor(c.window, c.cursor.x, c.cursor.y, corpus.area.w, corpus.area.h, corpus.band), c.zone);
  });
}
