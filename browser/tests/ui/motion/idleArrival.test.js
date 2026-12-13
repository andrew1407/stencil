// The "＋ Blank image" card's arrival (ui/motion/control/idleArrival.js) wears the interface's motion: Sliding
// slides it up, Neon traces its rim in light (its slide-and-glow the fallback where nothing can paint), Transition grows
// it, and None plays nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement, setClassList } from '../../helpers/dom.js';
import { paintRecorder } from '../../helpers/recordingCtx.js';
import { installMemoryStorage } from '../../helpers/memoryStorage.js';

installMemoryStorage();
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { arriveIdleCard } = await import('../../../js/ui/motion/control/idleArrival.js');

const card = () => {
  const classes = new Set();
  return { classes, offsetWidth: 0, querySelector: () => null, addEventListener() {},
    classList: setClassList(classes) };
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

// A page Neon can paint its light on: the light's canvas lands in the body, and the card wears no fallback flight.
test('under Neon the card is traced in by its own light before any fallback; an open window over it takes the fallback', () => {
  const frames = [];
  const doc = installDom({}, { requestAnimationFrame: (fn) => frames.push(fn), cancelAnimationFrame() {},
    getComputedStyle: () => ({ getPropertyValue: () => '', borderRadius: '8px' }) });
  doc.createElement = (tag) => createStubElement(tag, tag === 'canvas' ? { getContext: () => paintRecorder() } : {});
  let open = [];
  doc.querySelectorAll = (sel) => (sel === '.app-modal-overlay.modal-open' ? open : []);
  try {
    setMotionPrefs({ mode: 'neon' });
    const button = createStubElement('button', { getBoundingClientRect: () => ({ left: 10, top: 10, width: 120, height: 80, right: 130, bottom: 90 }),
      animate: () => ({ cancel() {}, finished: Promise.resolve() }), isConnected: true });
    const wrap = Object.assign(card(), { querySelector: (sel) => (sel === '.idle-create-btn' ? button : null) });
    arriveIdleCard(wrap);
    assert.deepEqual([[...wrap.classes], doc.body.children.length], [[], 1], 'the light plays, and no flight class goes on');
    open = [{ contains: () => false }];
    const covered = Object.assign(card(), { querySelector: (sel) => (sel === '.idle-create-btn' ? button : null) });
    arriveIdleCard(covered);
    assert.deepEqual([...covered.classes], ['idle-arriving-neon'], 'under an open window the card arrives in the page alone');
  } finally { doc.restore(); }
});