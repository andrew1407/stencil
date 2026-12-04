// Neon's show and hide (js/ui/motion/control/revealNeon.js, revealControls.js, the project name's buttons): a show
// traces the rim in two arms with hot tips and lands in a flash; a hide flickers and retracts; nothing is left at
// either end; and under Neon a group's reveal plays it where Sliding would slide the group.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';
import { paintRecorder } from '../../helpers/recordingCtx.js';

installMemoryStorage();
const { paintRevealNeon, neonReveal } = await import('../../../js/ui/motion/control/revealNeon.js');

const recorder = () => paintRecorder();
const look = { radius: 10, colors: [[124, 58, 237], [60, 90, 240]] };
const BOX = { x: 14, y: 14, w: 120, h: 28 };
const frame = (on, t) => { const ctx = recorder(); paintRevealNeon(ctx, BOX, on, t, look, 6); return ctx.calls; };
const count = (calls, k) => calls.filter((c) => c === k).length;

test('a show traces both arms of the rim with hot tips, then flashes, and leaves nothing at the end', () => {
  const early = frame(true, 0.2);
  assert.equal(count(early, 'stroke'), 8, 'two arms, four layers each');
  assert.equal(count(early, 'arc'), 2, 'a hot tip on each arm');
  assert.ok(count(frame(true, 0.7), 'arc') >= 1, 'the landing flash');
  assert.equal(count(frame(true, 1), 'stroke'), 0);
});

test('a hide starts from the whole lit rim and is gone by the end', () => {
  assert.equal(count(frame(false, 0.05), 'stroke'), 8);
  assert.equal(count(frame(false, 1), 'stroke'), 0);
});

test('nothing plays without a page to paint on', () => {
  assert.equal(neonReveal(null, true), false);
  assert.equal(neonReveal({ getBoundingClientRect: () => ({ left: 0, top: 0, width: 40, height: 20 }) }, true), false);
});

test('under Neon a group reveal and the name buttons\' hover play it', () => {
  const reveal = readFileSync(new URL('../../../js/ui/motion/control/revealControls.js', import.meta.url), 'utf8');
  assert.match(reveal, /neonMotion\(\) \? neonFx/, 'Neon picks its own light before Sliding\'s flow');
  assert.match(reveal, /neonReveal\(el, dir === 'in', \{ ms, r, live: !whole, whole, from \}\)/, 'a sliding group\'s rim follows its live box, a badge\'s frames it whole');
  const mirrors = readFileSync(new URL('../../../js/ui/settings/settingMirrors.js', import.meta.url), 'utf8');
  assert.match(mirrors, /revealControls\(el\('formula-inputs'\), checked, 'inline-flex', \{ from: /, 'the formula inputs are led out of the f(x,y) pill');
  const name = readFileSync(new URL('../../../js/ui/bindings/controls/projectNameField.js', import.meta.url), 'utf8');
  assert.match(name, /neonReveal\(b, true/);
  assert.match(name, /neonReveal\(b, false/);
});
