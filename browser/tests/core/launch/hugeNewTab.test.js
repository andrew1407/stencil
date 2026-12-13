// "Open in new tab" with a picture past Chrome's URL cap (user report: about:blank#blocked):
// DrawingApp.openImageNewTab must open a short URL and the new tab must claim the bytes whole.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom } from '../../helpers/dom.js';

const opened = [];
installDom({}, {
  window: { dispatchEvent: () => {}, addEventListener: () => {}, open: (url, target) => opened.push([url, target]) },
  location: { origin: 'https://example.test', pathname: '/stencil/', hash: '', search: '' },
});

const { DrawingApp } = await import('../../../js/core/drawingApp.js');
const { claimHandoff, pendingOffers, FRAGMENT_MAX } = await import('../../../js/core/launch/handoff.js');

// A 12 MB frame as a data URL, six times past the cap.
const HUGE = 'data:image/png;base64,' + 'A'.repeat(12 * 1024 * 1024);
globalThis.FileReader = class {
  readAsDataURL() { this.result = HUGE; queueMicrotask(() => this.onload?.()); }
};

const fragmentOf = (url) => JSON.parse(decodeURIComponent(url.slice(url.indexOf('#stencil=') + 9)));

for (const incognito of [false, true]) {
  test(`a 12 MB image opens a short new-tab URL and arrives whole${incognito ? ' (incognito)' : ''}`, async () => {
    opened.length = 0;
    DrawingApp.prototype.openImageNewTab.call({}, { name: 'videoframe_5257.png' }, incognito);
    await new Promise((r) => setTimeout(r, 0));

    assert.equal(opened.length, 1);
    const [url, target] = opened[0];
    assert.equal(target, '_blank');
    assert.ok(url.length <= FRAGMENT_MAX, `URL is ${url.length} chars, cap ${FRAGMENT_MAX}`);
    assert.ok(url.startsWith('https://example.test/stencil/#stencil='));
    const frag = fragmentOf(url);
    assert.equal(frag.dataUrl, undefined, 'no bytes in the URL');
    assert.equal(!!frag.incognito, incognito, 'incognito is known before the claim');
    assert.equal(pendingOffers(), 1);

    const full = await claimHandoff(frag.handoff);
    assert.equal(full.dataUrl.length, HUGE.length);
    assert.equal(full.dataUrl, HUGE);
    assert.equal(full.name, 'videoframe_5257.png');
    assert.equal(!!full.incognito, incognito);
    assert.equal(pendingOffers(), 0);
  });
}
