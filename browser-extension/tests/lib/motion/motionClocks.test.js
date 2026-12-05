// The motion clocks lib/motion carries as literals (lib/ may not import config/) and that the shared table also
// holds: each module's live value is pinned to the extension's drift-tested copy of common/config/motion.json, so
// a retune there fails here until the literal follows. Browser twin: the same keys read live through ui/motion/tune.js.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import * as tips from '../../../src/lib/motion/tips.js';
import * as chatFx from '../../../src/lib/motion/chatFx.js';

const { ui } = JSON.parse(readFileSync(new URL('../../../src/config/motion.json', import.meta.url), 'utf8'));

test('the tip clocks match the shared motion table', () => {
  for (const key of ['TIP_GROW_MS', 'TIP_SHRINK_MS', 'TIP_SLIDE_IN_MS', 'TIP_SLIDE_OUT_MS']) assert.equal(tips[key], ui[key], key);
});

test('the chat clocks match the shared motion table', () => {
  assert.equal(chatFx.CHAT_SIDE_MS, ui.CHAT_SIDE_MS);
  assert.equal(chatFx.CHAT_SLIDE_MS, ui.CHAT_SLIDE_MS);
});
