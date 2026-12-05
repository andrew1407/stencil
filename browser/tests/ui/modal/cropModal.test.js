// The crop window (js/ui/modal/cropModal.js): the picture is sized to the window's own free room by cropFit.js,
// never by viewport units; and the crop box drag it shares with the Open-Image dialog (openImage/crop.js) takes
// any pointer — mouse, pen or a finger — and gives every window listener back on release.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { StencilCropModal } from '../../../js/ui/modal/cropModal.js';

const win = createStubElement('window');
globalThis.window = win;
const { createCropOverlay, freshCropState } = await import('../../../js/ui/openImage/crop.js');

const html = StencilCropModal.inner();
const styleOf = (re) => (re.exec(html) || [])[1] ?? '';

test('the picture fills its stage, and the stage is sized by the window, not the viewport', () => {
  const img = styleOf(/<img id="crop-image-el"[^>]*style="([^"]*)"/);
  assert.match(img, /width:100%;height:100%/, 'the image is exactly the stage the box is drawn over');
  assert.doesNotMatch(img, /v[wh]\b/, 'no viewport-unit cap: a resized window would never rescale it');
  const stage = styleOf(/<div id="crop-stage" style="([^"]*)"/);
  assert.match(stage, /flex:none/, 'the stage keeps the size cropFit gives it');
});

test('the stage sits in a frame that takes the body\'s free room, and the body never scrolls', () => {
  const frame = /<div class="crop-fit" style="([^"]*)">\s*<div id="crop-stage"/.exec(html);
  assert.ok(frame, 'the stage\'s parent is the free-room frame');
  assert.match(frame[1], /flex:1 1 auto;min-height:0;align-self:stretch/);
  const body = styleOf(/<div class="settings-body" style="([^"]*)"/);
  assert.match(body, /overflow:hidden/, 'a scrolling body is what cut the picture\'s bottom off');
  assert.match(body, /min-height:0/);
  assert.ok(html.indexOf('id="crop-dims"') < html.indexOf('class="settings-footer"'),
    'the size line stays in the body, the footer below it');
});

const rig = () => {
  const handles = [0, 1, 2, 3].map((c) => Object.assign(createStubElement('span'), { dataset: { corner: String(c) } }));
  const box = createStubElement('div', { querySelectorAll: () => handles });
  const els = { box, shade: createStubElement('div'), dims: createStubElement('div'), orient: createStubElement('button') };
  const media = createStubElement('img', { getBoundingClientRect: () => ({ left: 0, top: 0, width: 400, height: 300 }) });
  const state = Object.assign(freshCropState(), { iw: 400, ih: 300, scale: 1, aspect: 1, rect: { x: 100, y: 100, width: 100, height: 100 } });
  const crop = createCropOverlay({ state, els, pageDims: () => ({ width: 10, height: 10 }), media: () => media, pinFaces: false });
  return { box, handles, state, crop };
};
const down = (el, x, y, pointerId = 1) => el.dispatch('pointerdown', { clientX: x, clientY: y, pointerId, preventDefault() {}, stopPropagation() {} });
const windowListeners = () => ['pointermove', 'pointerup', 'pointercancel'].reduce((n, t) => n + (win.listeners[t]?.length ?? 0), 0);

test('a pointer drag on the box moves the rect, and its release leaves no listener behind', () => {
  const { box, state } = rig();
  assert.equal(box.style.touchAction, 'none', 'a finger on the box drags it rather than panning the page');
  down(box, 150, 150);
  assert.equal(windowListeners(), 3);
  win.dispatch('pointermove', { clientX: 170, clientY: 160, pointerId: 1 });
  assert.deepEqual([state.rect.x, state.rect.y], [120, 110]);
  win.dispatch('pointermove', { clientX: 400, clientY: 400, pointerId: 2 });
  assert.deepEqual([state.rect.x, state.rect.y], [120, 110], 'another pointer does not steer it');
  win.dispatch('pointerup', { pointerId: 1 });
  assert.equal(windowListeners(), 0, 'every listener the drag took is given back');
});

test('a corner handle resizes; a cancelled pointer ends the drag like a release', () => {
  const { handles, state } = rig();
  down(handles[2], 200, 200);
  win.dispatch('pointermove', { clientX: 250, clientY: 250, pointerId: 1 });
  assert.ok(state.rect.width > 100, 'the bottom-right corner grew it');
  win.dispatch('pointercancel', { pointerId: 1 });
  assert.equal(windowListeners(), 0);
  const before = { ...state.rect };
  win.dispatch('pointermove', { clientX: 10, clientY: 10, pointerId: 1 });
  assert.deepEqual(state.rect, before);
});
