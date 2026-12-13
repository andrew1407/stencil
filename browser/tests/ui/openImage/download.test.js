// A remote clip the Open-Image preview downloads to scrub locally (js/ui/openImage/previewFlow.js) is given up
// with what it would have been shown in: a new source, the window's close (mediaPairs.js pauseAll) or a reset.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';

const { createMediaPairs } = await import('../../../js/ui/openImage/mediaPairs.js');

const media = (tag) => createStubElement(tag, { cloneNode: () => media(tag), after() {}, pause() {} });
const rig = () => createMediaPairs({ previewImg: media('img'), previewVideo: media('video'), statusEl: createStubElement('div'),
  tab: () => 'url', onDecode() {}, onFrameBounds() {}, onSeeked() {} });

for (const [what, end] of [['a new source', (p) => p.revoke(p.st())], ['the close', (p) => p.pauseAll()], ['a reset', (p) => p.resetAll()]]) {
  test(`${what} aborts a download still in flight`, () => {
    const pairs = rig();
    const download = new AbortController();
    pairs.st().download = download;
    end(pairs);
    assert.equal(download.signal.aborted, true);
    assert.equal(pairs.st().download, null);
  });
}
