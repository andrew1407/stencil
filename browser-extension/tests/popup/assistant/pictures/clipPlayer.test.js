// src/popup/assistant/pictures/{clipTimeline,clipPlayer}.js — a reply clip's frame arithmetic at
// 30 frames per second (a GIF's timeline its delays), and the scrub bar and Frame field kept in
// step both ways, either pausing on its frame (llm-chat.md §14.6); dispose gives back what it took.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  CLIP_FPS, frameOfSeconds, gifDelayMs, gifFrameAt, gifTimeline, lastFrameOf, secondsOfFrame,
} from '../../../../src/popup/assistant/pictures/clipTimeline.js';
import { createClipSync, mountClip } from '../../../../src/popup/assistant/pictures/clipPlayer.js';
import { stubDoc, stubEl } from '../../../helpers/domStub.js';

test('frames count at the Open Image dialog\'s 30 per second, clamped to the clip', () => {
  assert.equal(CLIP_FPS, 30);
  assert.equal(lastFrameOf(2), 59);
  assert.equal(lastFrameOf(0), 0);
  assert.equal(lastFrameOf(Infinity), 0);
  assert.equal(frameOfSeconds(1, 59), 30);
  assert.equal(frameOfSeconds(9, 59), 59);
  assert.equal(frameOfSeconds(-1, 59), 0);
  assert.equal(secondsOfFrame(45), 1.5);
});

test('a GIF\'s timeline is its delays added up, a delay of 10 ms or less playing at 100', () => {
  assert.equal(gifDelayMs(0), 100);
  assert.equal(gifDelayMs(10), 100);
  assert.equal(gifDelayMs(40), 40);
  const tl = gifTimeline([40, 0, 60]);
  assert.deepEqual(tl, { starts: [0, 40, 140], totalMs: 200 });
  assert.deepEqual([0, 39, 40, 139, 140, 199].map((ms) => gifFrameAt(tl, ms)), [0, 0, 1, 1, 2, 2]);
  assert.equal(gifFrameAt(tl, 240), 1, 'the loop wraps');
  assert.equal(gifFrameAt(gifTimeline([]), 50), 0);
});

// A clip media double: time and play state set by the test, every call recorded.
const fakeMedia = (seconds = 2, paused = false) => {
  const m = {
    el: stubEl('video'), seconds, paused, time: 0, seeks: [], disposed: 0, onState: () => {},
    pause() { if (!m.paused) { m.paused = true; m.onState(); } },
    play() { if (m.paused) { m.paused = false; m.onState(); } },
    seek(s) { m.time = s; m.seeks.push(s); },
    frame: async () => m.source,
    dispose() { m.disposed++; },
  };
  return m;
};
const rafRig = () => {
  const queue = new Map();
  let next = 1;
  return {
    queue,
    raf: (fn) => { queue.set(next, fn); return next++; },
    caf: (id) => queue.delete(id),
    step: () => { const fns = [...queue.values()]; queue.clear(); fns.forEach((fn) => fn()); },
  };
};
const inputs = () => ({ scrub: stubEl('input'), field: stubEl('input') });

test('playing, the field and the bar follow the clip; paused, the loop stops', () => {
  const media = fakeMedia(2);
  const r = rafRig();
  const { scrub, field } = inputs();
  const sync = createClipSync({ media, scrub, field, raf: r.raf, caf: r.caf });
  assert.equal(sync.last, 59);
  sync.onState();
  media.time = 1;
  r.step();
  assert.deepEqual([field.value, scrub.value], ['30', '30']);
  media.time = 1.5;
  r.step();
  assert.equal(scrub.value, '45');
  media.paused = true;
  sync.onState();
  assert.equal(r.queue.size, 0);
});

test('moving the bar pauses on its frame and names it in the field, and the field moves the bar', () => {
  const media = fakeMedia(2);
  const r = rafRig();
  const { scrub, field } = inputs();
  const sync = createClipSync({ media, scrub, field, raf: r.raf, caf: r.caf });
  media.onState = sync.onState;
  sync.onState();
  scrub.value = '12';
  scrub.fire('input');
  assert.equal(media.paused, true);
  assert.deepEqual(media.seeks, [12 / 30]);
  assert.equal(field.value, '12');
  assert.equal(r.queue.size, 0, 'paused: no follow loop');
  field.value = '200';
  field.fire('input');
  assert.deepEqual([field.value, scrub.value], ['59', '59'], 'clamped to the last frame');
  assert.equal(media.seeks.at(-1), 59 / 30);
  assert.equal(sync.frameNow(), 59);
  sync.dispose();
  assert.equal((scrub.handlers.input || []).length + (field.handlers.input || []).length, 0);
});

const canvasDoc = (log) => stubDoc({
  createElement: (t) => stubEl(t, t === 'canvas' ? {
    getContext: () => ({ drawImage: (src, x, y, w, h) => log.push(['draw', src.id, w, h]) }),
    toDataURL: (type) => `data:${type};base64,UE5H`,
  } : {}),
});

test('mounted, the clip stands paused above Play, its bar and Frame row; Play toggles; still() is its frame as PNG', async () => {
  const log = [];
  const doc = canvasDoc(log);
  const media = fakeMedia(1, true);
  media.source = { id: 'frame', close: () => log.push(['close']) };
  const r = rafRig();
  const fig = stubEl('div');
  const clip = { mediaType: 'image/gif', data: 'R0lG', width: 32, height: 24 };
  const player = mountClip(fig, clip, { makeMedia: (c, deps) => { media.onState = deps.onState; return media; }, doc, raf: r.raf, caf: r.caf });
  const [el, bar, row] = fig.children;
  const [play, scrub] = bar.children;
  assert.equal(el, media.el);
  assert.equal(bar.className, 'chat-clip-bar');
  assert.deepEqual([play.className, play.getAttribute('aria-label'), play.dataset.state], ['icon-btn chat-clip-play', 'Play', 'paused']);
  assert.match(play.innerHTML, /ic-play/);
  assert.equal(scrub.type, 'range');
  assert.equal(scrub.max, '29');
  assert.equal(row.children[0].textContent, 'Frame');
  assert.deepEqual([row.children[1].type, row.children[1].className, row.children[1].max], ['number', 'num', '29']);
  assert.equal(r.queue.size, 0, 'nothing moves until played');
  play.click();
  assert.deepEqual([media.paused, play.getAttribute('aria-label'), r.queue.size], [false, 'Pause', 1]);
  assert.match(play.innerHTML, /ic-pause/);
  scrub.value = '9';
  scrub.fire('input');
  assert.deepEqual([media.paused, play.getAttribute('aria-label'), row.children[1].value], [true, 'Play', '9'], 'a scrub stops it');
  play.click();
  row.children[1].value = '4';
  row.children[1].fire('input');
  assert.equal(media.paused, true, 'editing Frame stops it');
  play.click();
  play.click();
  assert.equal(media.paused, true, 'the button again stops it');
  el.fire('click');
  assert.equal(media.paused, false, 'a click on the clip plays it too');
  const still = await player.still();
  assert.deepEqual(still, { mediaType: 'image/png', data: 'UE5H', dataUrl: 'data:image/png;base64,UE5H', width: 32, height: 24 });
  assert.deepEqual(log, [['draw', 'frame', 32, 24], ['close']], 'a decoded frame is closed once drawn');
  player.dispose();
  assert.equal(media.disposed, 1);
  assert.equal(r.queue.size, 0);
  assert.equal((el.handlers.click || []).length + (play.handlers.click || []).length, 0);
});
