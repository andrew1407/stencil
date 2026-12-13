// The incognito frame traces the canvas VIEWPORT (js/ui/panel/mainContent.js): rendered inside
// the scrollport ahead of the canvas container, sticky in CSS, and sized from the viewport's
// own box, which the wired panel republishes on resize and never per scroll.
import { test } from 'node:test';
import assert from 'node:assert';
import { layout } from '../../../js/ui/layout.js';
import { StencilMainContent } from '../../../js/ui/panel/mainContent.js';
import { createStubElement, installDom } from '../../helpers/dom.js';

const markup = layout();

// The frame belongs to the EDITOR: it traces the whole visible canvas region, picture and
// empty ground, at any zoom — round the image alone it reads as a selection (user report).
test('the incognito frame traces the canvas VIEWPORT, not the picture', (t) => {
    // It lives in the VIEWPORT (the scrollport), not in the shrink-wrapping container.
    const vpAt = markup.indexOf('id="canvas-viewport"');
    const frameAt = markup.indexOf('class="incognito-frame"');
    const containerAt = markup.indexOf('id="canvas-container"');
    assert.ok(vpAt > -1 && frameAt > vpAt && frameAt < containerAt,
        'the frame is a child of the viewport, ahead of the canvas container');
    // Sticky, and sized in pixels from the viewport's own box: rows in tests/ui/cssContracts/toolbar.test.js.
    // The publisher: the viewport's INNER box (less any scrollbar), on resize only —
    // sticky already handles scrolling, so nothing runs per scroll frame.
    const doc = installDom({ autoCreateById: true }, { matchMedia: () => ({ matches: false }) });
    t.after(doc.restore);
    const observers = [];
    globalThis.ResizeObserver = class { constructor(fn) { observers.push(this); this.fn = fn; } observe(el) { this.el = el; } };
    const vp = doc.register('canvas-viewport', createStubElement('div', { clientWidth: 640, clientHeight: 480 }));
    Object.create(StencilMainContent.prototype).wire(null);
    delete globalThis.ResizeObserver;
    assert.deepStrictEqual([vp.style['--vp-w'], vp.style['--vp-h']], ['640px', '480px']);
    Object.assign(vp, { clientWidth: 900, clientHeight: 300 });
    observers.find((o) => o.el === vp).fn();
    assert.deepStrictEqual([vp.style['--vp-w'], vp.style['--vp-h']], ['900px', '300px'], 'a resize republishes');
    assert.strictEqual(vp.listeners.scroll, undefined, 'no per-scroll work');
});
