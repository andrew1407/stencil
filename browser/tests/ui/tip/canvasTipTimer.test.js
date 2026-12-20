// The canvas tooltip's own reveal delay and hide (js/ui/tip/tooltipHover.js scheduleReveal, js/ui/tip/tooltip.js hide)
// on the real timer: a target shows once it has been hovered for the delay; hovering the same target feeds fresher
// content without re-arming; another target drops the wait (or takes down the one on screen) and starts its own;
// an immediate reveal skips the wait; and a hide drops a pending reveal, so an abandoned target never pops in late.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDom, createStubElement } from '../../helpers/dom.js';

installDom({}, { window: createStubElement('window', { innerWidth: 1000, innerHeight: 800 }), matchMedia: () => ({ matches: true }) });
const { StencilTooltip } = await import('../../../js/ui/tip/tooltip.js');
const { scheduleReveal } = await import('../../../js/ui/tip/tooltipHover.js');
const DELAY = StencilTooltip.SHOW_DELAY_MS;

const rig = (t) => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const tip = new StencilTooltip();
  const shown = [];
  tip.style = { display: 'none' };
  tip.dust = () => {};
  tip.getBoundingClientRect = () => ({ left: 0, top: 0, width: 100, height: 40 });
  const show = (what) => () => { shown.push(what); tip.style.display = 'block'; };
  return { tip, shown, show, hover: (key, what, immediate = false) => scheduleReveal(tip, key, show(what), immediate) };
};

test('a target shows once hovered for the delay, with the freshest content it was fed, once', (t) => {
  const { tip, shown, hover } = rig(t);
  hover('line 1', 'first');
  t.mock.timers.tick(DELAY / 2);
  hover('line 1', 'fresher');
  t.mock.timers.tick(DELAY / 2 - 1);
  assert.deepEqual(shown, [], 'the same target does not re-arm, and the delay is not over');
  t.mock.timers.tick(1);
  assert.deepEqual([shown, tip.shownKey], [['fresher'], 'line 1']);
  hover('line 1', 'moved');
  assert.deepEqual(shown, ['fresher', 'moved'], 'on screen, the same target updates at once');
  t.mock.timers.tick(DELAY * 4);
  assert.equal(shown.length, 2, 'and nothing fires late');
});

test('another target while one waits drops that wait and starts its own full delay', (t) => {
  const { shown, hover } = rig(t);
  hover('line 1', 'one');
  t.mock.timers.tick(DELAY - 10);
  hover('line 2', 'two');
  t.mock.timers.tick(DELAY - 1);
  assert.deepEqual(shown, [], 'line 1 never shows; line 2 waits its own delay');
  t.mock.timers.tick(1);
  assert.deepEqual(shown, ['two']);
});

test('another target while one is on screen takes it down first', (t) => {
  const { tip, shown, hover } = rig(t);
  hover('line 1', 'one', true);
  assert.deepEqual([shown, tip.style.display], [['one'], 'block'], 'an immediate reveal skips the wait');
  hover('point 3', 'three');
  assert.deepEqual([tip.style.display, tip.shownKey], ['none', null], 'the old one goes at once');
  t.mock.timers.tick(DELAY);
  assert.deepEqual([shown, tip.shownKey], [['one', 'three'], 'point 3']);
});

test('a hide drops the pending reveal: the abandoned target never pops in late', (t) => {
  const { tip, shown, hover } = rig(t);
  hover('line 1', 'one');
  t.mock.timers.tick(DELAY - 1);
  tip.hide();
  t.mock.timers.tick(DELAY * 4);
  assert.deepEqual([shown, tip.pendingKey, tip.showTimer], [[], null, null]);
});

test('an immediate reveal drops a wait already running', (t) => {
  const { shown, hover } = rig(t);
  hover('line 1', 'one');
  hover('line 2', 'two', true);
  t.mock.timers.tick(DELAY * 4);
  assert.deepEqual(shown, ['two']);
});

// Every move over empty canvas calls hide(); on a tip already gone that once settled it, cancelling the
// leaving dust/water/fire cloud on the next frame, so only slide/neon/transition (a copy) were seen leaving (user report).
test('a hide on a tip already hidden leaves its leaving cloud alone', (t) => {
  const { tip, hover } = rig(t);
  let stopped = 0;
  tip.classList = { remove: () => {} };
  hover('line 1', 'one', true);
  tip.hide();
  tip.__dustHost = { __stop: () => { stopped++; }, remove: () => {} };
  tip.hide();
  tip.hide();
  assert.equal(stopped, 0, 'the cloud flies on');
  tip.hide({ instant: true });
  assert.equal(stopped, 1, 'an instant hide still settles it');
});
