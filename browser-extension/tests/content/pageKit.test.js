// The page kit (src/content/pageKit/kit.js): the shared page code every injected script loads
// first. Its caps are the scanner's, its rasteriser is the one 1920 px / JPEG .92 still, each
// load replaces the last, and no page-side script reads chrome.storage.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { loadKit } from '../helpers/pageKit.js';
import { MAX_SCAN_ELEMENTS, MAX_VIDEO_FRAMES } from '../../src/lib/image/scan.js';
import { installDom, stubDoc, stubEl } from '../helpers/domStub.js';

test('the kit carries the scanner\'s caps', async () => {
  const kit = await loadKit();
  assert.equal(kit.MAX_SCAN_ELEMENTS, MAX_SCAN_ELEMENTS);
  assert.equal(kit.MAX_VIDEO_FRAMES, MAX_VIDEO_FRAMES);
});

test('a still is capped at 1920 px a side and encoded as JPEG .92', async () => {
  const kit = await loadKit();
  const drawn = [];
  const encoded = [];
  const canvas = () => stubEl('canvas', {
    getContext: () => ({ drawImage: (...a) => drawn.push(a.slice(1)) }),
    toDataURL: (type, q) => { encoded.push([type, q]); return 'data:image/jpeg;base64,AA'; },
  });
  const restore = installDom({ document: stubDoc({ createElement: canvas }) });
  try {
    assert.equal(kit.drawFrame({ videoWidth: 3840, videoHeight: 2160 }), 'data:image/jpeg;base64,AA');
    kit.drawFrame({ videoWidth: 640, videoHeight: 360 });
    kit.drawFrame({ videoWidth: 4000, videoHeight: 1000 }, 800);
    assert.deepEqual(drawn, [[0, 0, 1920, 1080], [0, 0, 640, 360], [0, 0, 800, 200]]);
    assert.deepEqual(encoded[0], ['image/jpeg', 0.92]);
  } finally { restore(); }
});

test('each load replaces the kit, hidden from enumeration, so a reloaded extension never runs a stale copy', async () => {
  const first = await loadKit('scan');
  assert.equal(typeof first.scan, 'function');
  const second = await loadKit();
  assert.notEqual(second, first);
  assert.equal(second.scan, undefined, 'an entry rides only with its own load');
  assert.equal(Object.keys(globalThis).includes('__stencilPageKit'), false);
});

test('the URL helpers read every url() the way the tested modules do', async () => {
  const kit = await loadKit();
  assert.deepEqual(kit.extractCssUrls('url("a.png"), url( b.png ), url(#x), none'), ['a.png', ' b.png ', '#x']);
  assert.deepEqual(kit.cssImageUrls('url("a.png"), url( b.png ), url(#x)'), ['a.png', 'b.png']);
  assert.deepEqual(kit.srcsetUrls('a.png 1x, b.png 2x'), ['a.png', 'b.png']);
});

// Page-side code runs where a compromised renderer could read what it reads: LLM keys and server
// tokens live in storage.local, so no content script, kit script or injected entry touches storage.
const pageSide = () => {
  const dir = (rel) => readdirSync(new URL(rel, import.meta.url)).filter((f) => f.endsWith('.js'))
    .map((f) => [`${rel}${f}`, readFileSync(new URL(`${rel}${f}`, import.meta.url), 'utf8')]);
  return [...dir('../../src/content/'), ...dir('../../src/content/pageKit/')];
};

test('no page-side script reads or writes chrome.storage', () => {
  const files = pageSide();
  assert.ok(files.length >= 15, 'the walk found the content scripts');
  for (const [name, src] of files) assert.equal(/\bstorage\s*\.\s*(local|sync|session|onChanged)\b/.test(src), false, `${name} touches chrome.storage`);
});
