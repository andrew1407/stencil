// A clip's playback (llm-chat.md §14.6): the GIF player (js/ui/clip/gifPlayer.js) answering the <video> calls,
// playing on its delays, seeking, and letting its decoder and every frame go on unload or once it has left the
// page; and the Frame row (js/ui/clip/frameScrub.js) keeping the field and the bar in step, pausing on a move.
import { test, mock } from 'node:test';
import assert from 'node:assert/strict';
import { createGifPlayer } from '../../../js/ui/clip/gifPlayer.js';
import { createFrameScrub } from '../../../js/ui/clip/frameScrub.js';
import { gifTimeline } from '../../../js/core/export/gifFrames.js';

const fakeCanvas = () => Object.assign(new EventTarget(), {
  width: 0, height: 0, isConnected: true, drawn: [],
  getContext() { return { drawImage: (f) => this.drawn.push(f.index) }; },
});
// An opened GIF over `delays`, counting frames out and closed.
const fakeGif = (delays) => {
  const tally = { out: 0, closed: 0, gifClosed: 0 };
  const gif = { width: 8, height: 6, frameCount: delays.length, timeline: gifTimeline(delays),
    frame: async (i) => { tally.out += 1; return { index: i, close: () => { tally.closed += 1; } }; },
    close: () => { tally.gifClosed += 1; } };
  return { gif, tally };
};
const manualTimers = () => {
  const due = [];
  return { due, setTimer: (fn, ms) => { due.push({ fn, ms }); return due.length; }, clearTimer: () => { due.length = 0; },
    run: async () => { const t = due.shift(); t.fn(); await new Promise((r) => setTimeout(r, 0)); } };
};
const events = (el, types) => {
  const seen = [];
  for (const t of types) el.addEventListener(t, () => seen.push(t));
  return seen;
};
const flush = () => new Promise((r) => setTimeout(r, 0));

test('a GIF player loads like a video: its size, its timeline, frame 0 painted, loadeddata, then plays its delays', async () => {
  const canvas = fakeCanvas();
  const { gif, tally } = fakeGif([100, 50, 200]);
  const timers = manualTimers();
  const player = createGifPlayer({ canvas, open: async () => gif, ...timers });
  const seen = events(player, ['loadeddata', 'timeupdate', 'play', 'pause', 'seeked']);
  assert.equal(player.readyState, 0);
  player.autoplay = true;
  await player.loadBlob(new Blob(['GIF89a']));
  assert.deepEqual([canvas.width, canvas.height, player.videoWidth, player.duration, player.readyState], [8, 6, 8, 0.35, 4]);
  assert.deepEqual(canvas.drawn, [0]);
  assert.equal(player.paused, false);
  assert.equal(timers.due[0].ms, 100);
  await timers.run();
  assert.equal(timers.due[0].ms, 50, 'the next wait is the next frame\'s delay');
  await timers.run();
  await timers.run();
  assert.deepEqual(canvas.drawn, [0, 1, 2, 0], 'it loops');
  player.pause();
  assert.equal(timers.due.length, 0);
  player.currentTime = 0.2;
  await flush();
  assert.deepEqual([canvas.drawn.at(-1), player.currentTime], [2, 0.2]);
  assert.deepEqual(seen, ['loadeddata', 'play', 'timeupdate', 'timeupdate', 'timeupdate', 'pause', 'seeked', 'timeupdate']);
  player.unload();
  assert.deepEqual([tally.closed, tally.out, tally.gifClosed, player.readyState], [tally.out, 5, 1, 0]);
});

test('a GIF player that has left the page lets its decoder go at its next frame', async () => {
  const canvas = fakeCanvas();
  const { gif, tally } = fakeGif([100, 100]);
  const timers = manualTimers();
  const player = createGifPlayer({ canvas, open: async () => gif, ...timers });
  player.autoplay = true;
  await player.loadBlob(new Blob(['GIF89a']));
  await timers.run();
  canvas.isConnected = false;
  await timers.run();
  assert.deepEqual([tally.gifClosed, timers.due.length, player.paused], [1, 0, true]);
  assert.equal(tally.closed, tally.out);
});

test('a GIF that does not open fires error; a newer source wins over a slow one, which is closed', async () => {
  const canvas = fakeCanvas();
  const seen = events(canvas, ['error', 'loadeddata']);
  const failing = createGifPlayer({ canvas, open: async () => { throw new Error('no ImageDecoder'); } });
  await failing.loadBlob(new Blob(['x']));
  assert.deepEqual(seen, ['error']);
  const slow = fakeGif([100]), fast = fakeGif([100]);
  let release;
  const gate = new Promise((r) => { release = r; });
  const queue = [async () => { await gate; return slow.gif; }, async () => fast.gif];
  const player = createGifPlayer({ canvas: fakeCanvas(), open: () => queue.shift()() });
  const first = player.loadBlob(new Blob(['a']));
  await player.loadBlob(new Blob(['b']));
  release();
  await first;
  assert.deepEqual([slow.tally.gifClosed, fast.tally.gifClosed], [1, 0]);
});

const field = () => Object.assign(new EventTarget(), { value: '0', max: '0',
  style: { setProperty(k, v) { this[k] = v; } }, getBoundingClientRect: () => ({ width: 120 }) });

test('the Frame field and the bar stay in step both ways; moving either pauses the clip on that frame', () => {
  mock.timers.enable({ apis: ['setTimeout'] });
  try {
    const frameEl = field(), scrubEl = field(), media = field();
    const clip = { duration: 2, readyState: 4, currentTime: 0, paused: false, pause() { this.paused = true; } };
    const frame = createFrameScrub({ frameEl, scrubEl, video: () => clip, media: () => media });
    frame.syncFrameBounds();
    assert.deepEqual([frameEl.max, scrubEl.max], ['59', '59'], '2 s at 30 frames a second');
    scrubEl.value = '30';
    scrubEl.dispatchEvent(new Event('input'));
    assert.deepEqual([frameEl.value, clip.paused, scrubEl.style['--scrub-fill'], scrubEl.style.width], ['30', true, `${(30 / 59) * 100}%`, '120px']);
    mock.timers.tick(80);
    assert.equal(clip.currentTime, 1);
    frameEl.value = '45';
    frameEl.dispatchEvent(new Event('input'));
    assert.equal(scrubEl.value, '45');
    mock.timers.tick(80);
    assert.equal(clip.currentTime, 1.5);
    clip.currentTime = 0.5;
    frame.showLandedFrame(clip);
    assert.deepEqual([frameEl.value, scrubEl.value], ['15', '15'], 'a playing clip moves both');
  } finally { mock.timers.reset(); }
});

test('a GIF player stands paused on frame 0 until played (llm-chat §14.6)', async () => {
  const canvas = fakeCanvas();
  const { gif } = fakeGif([100, 100]);
  const timers = manualTimers();
  const player = createGifPlayer({ canvas, open: async () => gif, ...timers });
  await player.loadBlob(new Blob(['GIF89a']));
  assert.deepEqual([player.paused, timers.due.length, canvas.drawn], [true, 0, [0]]);
  await player.play();
  assert.deepEqual([player.paused, timers.due.length], [false, 1]);
});

test('the Frame row\'s play/pause names what a press does and sizes the row, not the bar, to the picture', () => {
  const attrs = {};
  const row = { style: {} };
  const playEl = Object.assign(new EventTarget(), { innerHTML: '', dataset: {}, setAttribute: (k, v) => { attrs[k] = v; } });
  const frameEl = field(), scrubEl = Object.assign(field(), { parentNode: row }), media = field();
  const clip = { duration: 1, readyState: 4, currentTime: 0, paused: true, muted: false, loop: false,
    play() { this.paused = false; return Promise.resolve(); }, pause() { this.paused = true; } };
  const frame = createFrameScrub({ frameEl, scrubEl, playEl, video: () => clip, media: () => media });
  frame.syncFrameBounds();
  assert.deepEqual([attrs['aria-label'], playEl.innerHTML.includes('ic-play')], ['Play', true]);
  playEl.dispatchEvent(new Event('click'));
  assert.deepEqual([clip.paused, clip.muted, clip.loop, attrs['aria-label'], playEl.innerHTML.includes('ic-pause')], [false, true, true, 'Pause', true]);
  frame.syncScrub();
  assert.deepEqual([row.style.width, scrubEl.style.width], ['120px', undefined]);
  playEl.dispatchEvent(new Event('click'));
  assert.deepEqual([clip.paused, attrs['aria-label']], [true, 'Play']);
});
