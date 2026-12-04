// The shared dock-zone corpus (common/fixtures/chat/dockZones.json) through dockZoneFor: a dragged chat window arms
// every band it overlaps, the cursor outside them included, and of two the one nearer the cursor. The desktop walks
// the same file (desktop/tests/app/drag/dockZoneRule.headless.cpp).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { dockZoneFor, DOCK_ZONE_BAND } from '../../../js/ui/chat/geometry.js';

const corpus = JSON.parse(readFileSync(new URL('../../../../common/fixtures/chat/dockZones.json', import.meta.url), 'utf8'));

test('the corpus band is the browser\'s hit band', () => {
  assert.equal(corpus.band, DOCK_ZONE_BAND);
  assert.ok(corpus.cases.length >= 10);
});

for (const c of corpus.cases) {
  test(`dock zone: ${c.name}`, () => {
    assert.equal(dockZoneFor(c.window, c.cursor.x, c.cursor.y, corpus.area.w, corpus.area.h, corpus.band), c.zone);
  });
}
