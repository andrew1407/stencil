// The per-tab probe state (src/background/tabState.js): mirrored into storage.session, so a
// click that wakes a fresh worker still finds what the probe resolved; a closed tab drops it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installChromeStub } from '../helpers/chromeStub.js';

test('a probe survives the worker\'s maps, leaves its captured frame out, and goes with its tab', async () => {
  const stub = installChromeStub();
  const removed = [];
  chrome.tabs = { onRemoved: { addListener: (fn) => removed.push(fn) } };
  try {
    const ts = await import('../../src/background/tabState.js?sleep');
    const video = { frameId: 0, point: { x: 1, y: 2 }, rect: null, dpr: 2, posterShown: false };
    ts.recordProbe(5, { target: { url: 'data:image/jpeg;base64,AAAA', video: true, poster: 'https://c/p.jpg' }, video, poster: 'https://c/p.jpg' });
    ts.recordProbe(6, { target: { url: 'https://c/bg.png' }, video: null, poster: '' });
    await new Promise((r) => setTimeout(r, 0));
    for (const m of [ts.lastTargetByTab, ts.lastVideoByTab, ts.lastPosterByTab]) m.clear();
    const five = await ts.probeFor(5);
    assert.equal(five.target.url, undefined, 'the frame is recaptured, not kept');
    assert.equal(five.target.video, true);
    assert.deepEqual(five.video, video);
    assert.equal(five.poster, 'https://c/p.jpg');
    assert.equal((await ts.probeFor(6)).target.url, 'https://c/bg.png');
    assert.deepEqual(await ts.probeFor(7), { target: null, video: null, poster: '' });
    for (const fn of removed) fn(6);
    await new Promise((r) => setTimeout(r, 0));
    assert.deepEqual(Object.keys(stub.peekSession()), ['stencil-ctx-5']);
  } finally { stub.restore(); }
});

test('an inline picture too long to be a URL stays out of the session mirror, and the worker still holds it', async () => {
  const stub = installChromeStub();
  chrome.tabs = { onRemoved: { addListener() {} } };
  try {
    const ts = await import('../../src/background/tabState.js?bound');
    const big = `data:image/png;base64,${'A'.repeat(200_000)}`;
    ts.recordProbe(8, { target: { url: big, imgUrl: big, rect: { x: 1 } }, video: null, poster: big });
    await new Promise((r) => setTimeout(r, 0));
    assert.equal((await ts.probeFor(8)).target.url, big);
    assert.deepEqual(stub.peekSession()['stencil-ctx-8'], { target: { rect: { x: 1 } }, video: null, poster: '' });
  } finally { stub.restore(); }
});
