// src/popup/assistant/pictures/{clipProbe,clipMedia}.js and the clip half of view/bubble — a clip
// that does not play here (no ImageDecoder, a video that never decodes) is dropped at decode and
// counted; a GIF plays through ImageDecoder, a video through a revoked object URL; a clip's actions
// take its frame on screen and its menu leads with its two downloads (llm-chat.md §14.2, §14.6).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { probeClip } from '../../../../src/popup/assistant/pictures/clipProbe.js';
import { gifMedia, videoMedia } from '../../../../src/popup/assistant/pictures/clipMedia.js';
import { preparePictures } from '../../../../src/popup/assistant/pictures/view.js';
import { createPictureBubbles } from '../../../../src/popup/assistant/pictures/bubble.js';
import { stubDoc, stubEl } from '../../../helpers/domStub.js';

const GIF = { mediaType: 'image/gif', data: 'R0lGODlh' };
const WEBM = { mediaType: 'video/webm', data: 'GkXfow==' };

// An ImageDecoder double over `delays` (ms): every decoder and every frame counted open and closed.
const decoderRig = (delays, { size = [32, 24] } = {}) => {
  const rig = { open: 0, frames: 0 };
  rig.api = class {
    constructor() { rig.open++; this.tracks = { ready: Promise.resolve(), selectedTrack: { frameCount: delays.length } }; this.completed = Promise.resolve(); }
    decode({ frameIndex }) {
      rig.frames++;
      return Promise.resolve({ image: { frameIndex, displayWidth: size[0], displayHeight: size[1], duration: delays[frameIndex] * 1000, close: () => { rig.frames--; } } });
    }
    close() { rig.open--; }
  };
  return rig;
};
const urlRig = () => {
  const rig = { live: 0, made: [] };
  rig.api = { createObjectURL: () => { rig.live++; rig.made.push(`blob:${rig.made.length}`); return rig.made.at(-1); }, revokeObjectURL: () => { rig.live--; } };
  return rig;
};

test('a GIF probes to its frame size and the sum of its delays, every frame and the decoder closed', async () => {
  const dec = decoderRig([40, 0, 60]);
  assert.deepEqual(await probeClip(GIF, { decoderApi: dec.api }), { width: 32, height: 24, seconds: 0.2, delays: [40, 0, 60] });
  assert.deepEqual([dec.open, dec.frames], [0, 0]);
});

// "GIF89a" + a 9000x10 logical screen: the size is read from the header, before any decoder exists.
const WIDE_GIF = { mediaType: 'image/gif', data: btoa('GIF89a' + String.fromCharCode(0x28, 0x23, 10, 0)) };

test('a GIF past maxSide is refused before any frame decodes, and one that outlasts its budget is given up', async () => {
  const wide = decoderRig([40]);
  let made = 0;
  const counting = class extends wide.api { constructor(init) { super(init); made++; } };
  assert.equal(await probeClip(WIDE_GIF, { decoderApi: counting, maxSide: 8192 }), null);
  assert.equal(made, 0, 'no decoder was built for it');
  const viaView = { images: [WIDE_GIF] };
  await preparePictures(viaView, { probe: (c, deps) => probeClip(c, { ...deps, decoderApi: counting }), maxSide: 8192 });
  assert.deepEqual([viaView.dropped, made], [1, 0], 'the bubble hands its maxSide to the probe');

  const endless = decoderRig(Array.from({ length: 50_000 }, () => 10));
  let clock = 0;
  const now = () => { clock += 1; return clock; };
  assert.equal(await probeClip(GIF, { decoderApi: endless.api, timeoutMs: 100, now }), null);
  assert.deepEqual([endless.open, endless.frames], [0, 0], 'the decoder and every frame it gave are closed');
  assert.ok(clock < 200, `stopped at the deadline, after ${clock} ticks`);
});

test('with no ImageDecoder a GIF does not play here, and preparePictures drops and counts it', async () => {
  assert.equal(await probeClip(GIF, { decoderApi: undefined }), null);
  const result = { images: [GIF, WEBM, { mediaType: 'image/png', data: 'A' }], dropped: 0 };
  const probe = async (c) => (c.mediaType === 'video/webm' ? { width: 640, height: 360, seconds: 2 } : null);
  await preparePictures(result, { probe, decode: async () => ({ width: 1, height: 1 }), maxSide: 8192 });
  assert.equal(result.dropped, 1);
  assert.deepEqual(result.pictures.map((p) => [p.mediaType, !!p.clip, p.seconds ?? null]), [['video/webm', true, 2], ['image/png', false, null]]);
  const big = { images: [WEBM] };
  await preparePictures(big, { probe: async () => ({ width: 9000, height: 10, seconds: 1 }), maxSide: 8192 });
  assert.equal(big.dropped, 1, 'a clip frame past maxSide is dropped too');
});

const videoDoc = () => {
  const made = [];
  const doc = stubDoc({ createElement: (t) => { const el = stubEl(t, { loads: 0, load() { this.loads++; }, play: () => Promise.resolve(), pause() {} }); made.push(el); return el; } });
  return { doc, made };
};

test('a video probes by its first decoded frame and gives its object URL back, an error dropping it', async () => {
  const urls = urlRig();
  const { doc, made } = videoDoc();
  const ok = probeClip(WEBM, { doc, urlApi: urls.api, timeoutMs: 1000 });
  Object.assign(made[0], { videoWidth: 640, videoHeight: 360, duration: 2 });
  made[0].fire('loadeddata');
  assert.deepEqual(await ok, { width: 640, height: 360, seconds: 2 });
  const bad = probeClip(WEBM, { doc, urlApi: urls.api, timeoutMs: 1000 });
  made[1].fire('error');
  assert.equal(await bad, null);
  assert.equal(urls.live, 0);
  assert.ok(made.every((v) => v.loads === 1 && !v.attrs.src));
});

test('a video that never decodes is given up at its timeout, and an endless duration is read by seeking past the end', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const urls = urlRig();
  const { doc, made } = videoDoc();
  const silent = probeClip(WEBM, { doc, urlApi: urls.api, timeoutMs: 8000 });
  t.mock.timers.tick(7999);
  assert.equal(urls.live, 1, 'still waiting just inside the timeout');
  t.mock.timers.tick(1);
  assert.equal(await silent, null);

  const recorded = probeClip(WEBM, { doc, urlApi: urls.api, timeoutMs: 8000 });
  Object.assign(made[1], { videoWidth: 320, videoHeight: 200, duration: Infinity });
  made[1].fire('loadeddata');
  assert.equal(made[1].currentTime, 1e9, 'the seek that makes the browser read the real length');
  made[1].duration = 3.5;
  made[1].fire('seeked');
  assert.deepEqual(await recorded, { width: 320, height: 200, seconds: 3.5 });
  assert.equal(urls.live, 0);
  assert.ok(made.every((v) => v.loads === 1 && !v.attrs.src));
});

test('a GIF whose decode fails part-way does not play here: the decoder and the frames it gave are closed', async () => {
  const dec = decoderRig([40, 40, 40, 40]);
  const failing = class extends dec.api {
    decode(at) { return at.frameIndex === 2 ? Promise.reject(new Error('corrupt frame')) : super.decode(at); }
  };
  assert.equal(await probeClip(GIF, { decoderApi: failing }), null);
  assert.deepEqual([dec.open, dec.frames], [0, 0]);
});

test('a video clip stands paused, muted and looping, and dispose unloads it, revokes its URL and drops its listeners', () => {
  const urls = urlRig();
  const { doc } = videoDoc();
  let heard = 0;
  const m = videoMedia({ ...WEBM, width: 640, height: 360, seconds: 2 }, { doc, urlApi: urls.api, onState: () => heard++ });
  assert.deepEqual([m.el.muted, m.el.loop, !!m.el.autoplay, m.el.src], [true, true, false, 'blob:0']);
  m.el.fire('pause');
  assert.equal(heard, 1);
  m.dispose();
  assert.equal(urls.live, 0);
  assert.equal(m.el.loads, 1);
  assert.equal((m.el.handlers.play || []).length + (m.el.handlers.pause || []).length, 0);
});

const tick = () => new Promise((r) => setTimeout(r, 0));

test('a GIF stands paused, plays onto a canvas; a seek draws its frame, a stale decode is closed undrawn, dispose closes all', async () => {
  const dec = decoderRig([100, 100, 100]);
  const drawn = [];
  const doc = stubDoc({ createElement: (t) => stubEl(t, { getContext: () => ({ drawImage: (img) => drawn.push(img.frameIndex) }) }) });
  let clock = 0;
  const m = gifMedia({ ...GIF, width: 32, height: 24, seconds: 0.3, delays: [100, 100, 100] }, { doc, decoderApi: dec.api, now: () => clock });
  assert.equal(m.paused, true, 'it stands on frame 0 until played');
  m.seek(0.15);
  m.seek(0.25);
  await tick();
  assert.deepEqual(drawn, [2], 'frame 0 and frame 1 landed after newer asks');
  assert.equal(dec.frames, 0);
  assert.equal(m.time, 0.25);
  m.play();
  clock = 100;
  assert.ok(Math.abs(m.time - 0.05) < 1e-9, 'the loop wraps at 300 ms');
  m.pause();
  const frame = await m.frame();
  assert.equal(frame.frameIndex, 0);
  frame.close();
  m.dispose();
  assert.deepEqual([dec.open, dec.frames], [0, 0]);
});

test('a playing GIF decodes nothing while its panel is hidden, and picks its frame up when shown again', async (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const dec = decoderRig([100, 100, 100]);
  let decodes = 0;
  const counting = class extends dec.api { decode(at) { decodes++; return super.decode(at); } };
  const drawn = [];
  const doc = stubDoc({ hidden: false, createElement: (tag) => stubEl(tag, { getContext: () => ({ drawImage: (img) => drawn.push(img.frameIndex) }) }) });
  let clock = 0;
  const m = gifMedia({ ...GIF, width: 32, height: 24, seconds: 0.3, delays: [100, 100, 100] }, { doc, decoderApi: counting, now: () => clock });
  m.play();
  doc.hidden = true;
  const before = decodes;
  for (const at of [100, 200, 300, 400]) { clock = at; t.mock.timers.tick(100); }
  assert.equal(decodes, before, 'four frame changes passed unseen');
  doc.hidden = false;
  clock = 500;
  t.mock.timers.tick(100);
  await Promise.resolve();
  assert.equal(decodes, before + 1);
  assert.equal(drawn.at(-1), 2, 'the frame the clock stands on');
  m.dispose();
  assert.deepEqual([dec.open, dec.frames], [0, 0]);
});

test('a clip\'s menu leads Download video, Download current frame; its actions take the frame on screen', async () => {
  const STILL = { mediaType: 'image/png', data: 'UE5H' };
  const calls = [];
  const players = [];
  const actions = {
    download: async (p) => { calls.push(['download', p.mediaType]); return { name: 'n', where: '' }; },
    saveTo: async (p) => { calls.push(['saveTo', p.mediaType]); return { name: 'n', where: 'locally' }; },
    openReplace: async (p) => { calls.push(['open', p.mediaType]); return { name: 'n', where: 'in a new editor' }; },
  };
  let hooks = null;
  const append = (bubble, pics, opts) => {
    hooks = opts;
    for (const p of pics) { const pl = { still: async () => STILL, disposed: 0, dispose() { this.disposed++; } }; players.push(pl); opts.onClip(p, pl); }
  };
  const view = { cards: [], warns: [], msgMeta: new Map(), addCard(i, text, ok) { this.cards.push({ text, ok }); }, addWarn() {} };
  const bubbles = createPictureBubbles({ view, actions, append });
  const clip = { ...WEBM, clip: true };
  bubbles.show(stubEl('div'), { pictures: [clip], origin: { name: 'x' } });
  const lead = bubbles.menuLead({ pictures: [clip], origin: { name: 'x' }, clicked: null });
  assert.deepEqual(lead.map((e) => e.label), ['Download video', 'Download current frame', 'Save image as project', 'Save image as project and open']);
  lead.forEach((e) => e.run());
  hooks.onOpen(clip);
  await tick();
  assert.deepEqual(calls, [['download', 'video/webm'], ['download', 'image/png'], ['saveTo', 'image/png'], ['saveTo', 'image/png'], ['open', 'image/png']]);
  assert.equal(view.cards.length, 3, 'a download tells only a failure');
  bubbles.dispose();
  assert.equal(players[0].disposed, 1);
  hooks.onSave(clip);
  await tick();
  assert.equal(view.cards.at(-1).text, 'Could not save the picture: the clip is no longer playing');
});
