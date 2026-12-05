// A window's flight leaves from its opener only while the opener is on screen (ui/modal/flight.js shownRect): in
// fullscreen the live toolbar stands in the strip, so the opener the user sees is the one measured.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement, installDom } from '../../helpers/dom.js';

const rect = (left, top, width, height) => () => ({ left, top, width, height, right: left + width, bottom: top + height });
const HIDDEN = rect(0, 0, 0, 0);

test('shownRect: an opener on screen answers with its rect, a hidden one with none', async () => {
  const shown = createStubElement('button', { id: 'projects-btn', getBoundingClientRect: rect(300, 8, 28, 24) });
  const doc = installDom({}, { window: { innerWidth: 1200, innerHeight: 800 } });
  try {
    const { shownRect } = await import('../../../js/ui/modal/flight.js');
    assert.deepEqual(shownRect(shown), shown.getBoundingClientRect());
    shown.getBoundingClientRect = HIDDEN;
    assert.equal(shownRect(shown), null, 'nothing shown: the flight falls from above');
    assert.equal(shownRect(null), null);
  } finally {
    doc.restore();
  }
});
