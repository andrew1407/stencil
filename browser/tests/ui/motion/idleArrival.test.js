// The "＋ Blank image" card's arrival (ui/motion/control/idleArrival.js) wears the interface's motion: Sliding
// slides it up, Neon traces its rim in light (its slide-and-glow the fallback where nothing can paint), Transition grows
// it, and None plays nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

installMemoryStorage();
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { arriveIdleCard } = await import('../../../js/ui/motion/control/idleArrival.js');

const card = () => {
  const classes = new Set();
  return { classes, offsetWidth: 0, querySelector: () => null, addEventListener() {},
    classList: { add: (...c) => c.forEach((x) => classes.add(x)), remove: (...c) => c.forEach((x) => classes.delete(x)) } };
};

test('each motion mode brings the card in its own way', () => {
  for (const [mode, want] of [['slide', 'idle-arriving-slide'], ['neon', 'idle-arriving-neon'], ['transition', 'idle-arriving']]) {
    setMotionPrefs({ mode });
    const wrap = card();
    arriveIdleCard(wrap);
    assert.deepEqual([...wrap.classes], [want], mode);
  }
});

test('with motion off it simply appears', () => {
  setMotionPrefs({ mode: 'none' });
  const wrap = card();
  arriveIdleCard(wrap);
  assert.deepEqual([...wrap.classes], []);
});

test('under Neon the card is traced in by revealNeon before any fallback', () => {
  const src = readFileSync(new URL('../../../js/ui/motion/control/idleArrival.js', import.meta.url), 'utf8');
  assert.match(src, /neonMotion\(\) && onTop && neonReveal\(card, true/);
});
