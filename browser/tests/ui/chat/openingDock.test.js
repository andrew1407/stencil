// chat/geometry.js openingDock: an unplaced chat opens along the top in a window taller than wide, else docked left.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { openingDock } from '../../../js/ui/chat/geometry.js';

test('a portrait window opens the chat at the top, a landscape or square one on the left', () => {
  assert.equal(openingDock(390, 844), 'top');
  assert.equal(openingDock(1280, 800), 'left');
  assert.equal(openingDock(800, 800), 'left');
  assert.equal(openingDock(0, 0), 'left', 'an unmeasured window keeps the old default');
});
