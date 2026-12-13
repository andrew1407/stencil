// js/ui/contextMenu/grow.js: a flyout row the menu's entry grow slid under a still pointer waits for the grow, so the
// grow is never cut short; a later hover or a plain row drops the wait.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { panelGrowsOf, createGrowWait } from '../../../js/ui/contextMenu/grow.js';
import { until, flush } from '../../helpers/timers.js';

const anim = (state = 'running') => {
  let done;
  const a = { playState: state, finished: new Promise((r) => { done = r; }) };
  return { a, end: () => done(a) };
};
const panel = (anims, parent = null) => ({ getAnimations: () => anims, parentElement: parent && { closest: () => parent } });

test('the grows of the row\'s panel and every panel above it, running CSS animations only', () => {
  const root = panel([anim().a, { playState: 'running', transitionProperty: 'opacity' }]);
  const sub = panel([anim('finished').a], root);
  const item = { closest: () => sub };
  assert.equal(panelGrowsOf(item, root).length, 1, 'the root\'s grow; not a finished one, not a transition');
});

test('the wait opens once the grows end; a later wait or a cancel drops the earlier one', async () => {
  const wait = createGrowWait();
  const opened = [];
  const g1 = anim();
  wait.after([g1.a], () => opened.push('first'));
  const g2 = anim();
  wait.after([g2.a], () => opened.push('second'));
  g1.end(); g2.end();
  await until(() => opened.length, 'the later wait opened');
  await flush();
  assert.deepEqual(opened, ['second']);
  const g3 = anim();
  wait.after([g3.a], () => opened.push('third'));
  wait.cancel();
  g3.end();
  await flush();   // the wait rides the animations' finished promises alone: nothing later than these turns
  assert.deepEqual(opened, ['second']);
});
