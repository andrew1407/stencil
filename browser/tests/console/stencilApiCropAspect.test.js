// crop({ aspect }) (js/console/stencilApi.js) — port of core/tests/cropSpec.test.cpp's
// aspect cases: shrink about the centre, exact fits, fractional centres and the 1px clamp.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStencil, cropApp, called, lastCall } from '../helpers/stencilApiRig.js';

const eq = (a, b) => Math.abs(a - b) < 1e-9;
const START = { x: 0, y: 0, width: 500, height: 500 };
const PHOTO = { x: 0, y: 0, width: 640, height: 480 };
const aspectApp = (rect) => cropApp(rect, { image: 4000, canvas: 200 });

// [what, the crop on screen, the crop() spec, the rect applyCrop commits as x, y, width, height]
const CASES = [
  // Edge rect 200x100 is too wide for 1:1 → width shrinks to 100, centred at x=100.
  ['shrinks the width about the centre', START, { x1: '0px', x2: '200px', y1: '0px', y2: '100px', aspect: '1:1' }, [50, 0, 100, 100]],
  // The same 200x100 rect is too tall for 4:1 → height shrinks to 50, centred at y=50.
  ['shrinks the height about the centre', START, { x1: '0px', x2: '200px', y1: '0px', y2: '100px', aspect: '4:1' }, [0, 25, 200, 50]],
  ['that already fits exactly is a no-op', START, { x1: '10px', x2: '210px', y1: '20px', y2: '120px', aspect: '2:1' }, [10, 20, 200, 100]],
  // No edges → the rect stays the current crop (headless: the full image), then fits 1:1; at the ratio already, untouched.
  ['alone applies to the current full rect', PHOTO, { aspect: '1:1' }, [80, 0, 480, 480]],
  ['alone at the current ratio leaves the rect', PHOTO, { aspect: '4:3' }, [0, 0, 640, 480]],
  // 101x100 rect, 1:1 → width 100, so x moves by half a pixel: 0.5 (no early rounding).
  ['keeps fractional centres exactly', START, { x1: '0px', x2: '101px', y1: '0px', y2: '100px', aspect: '1:1' }, [0.5, 0, 100, 100]],
  // Never grows past the resolved rect; 0.1px floored to 1px; the centre kept.
  ['degenerate result clamps to 1px, centre kept', START, { x1: '0px', x2: '100px', y1: '0px', y2: '100px', aspect: '1000:1' }, [0, 49.5, 100, 1]],
];

for (const [what, start, spec, want] of CASES) {
  test(`crop aspect ${what}`, () => {
    const app = aspectApp(start);
    createStencil(app).crop(spec);
    const [, r] = lastCall(app, 'applyCrop');
    assert.ok([r.x, r.y, r.width, r.height].every((v, i) => eq(v, want[i])), JSON.stringify(r));
  });
}

test('crop aspect invalid strings throw before any applyCrop commit', () => {
  for (const bad of ['0:3', '4:0', '-4:3', '4:-3', '4', '4:', ':3', '4:3:2',
                     'a:b', '4.5:3', '1e2:3', '']) {
    const app = aspectApp(PHOTO);
    assert.throws(() => createStencil(app).crop({ aspect: bad }),
                  /crop aspect must be "W:H" with positive integers/, JSON.stringify(bad));
    assert.equal(called(app, 'applyCrop').length, 0);
  }
});
