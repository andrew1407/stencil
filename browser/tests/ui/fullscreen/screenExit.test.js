// The screen ending behind a tab switch (Ctrl+Tab) settles the layout on the tab's return; one ended by Escape
// well before a later switch settles nothing (ui/fullscreen/screen.js onScreenExit).
import { test } from 'node:test';
import assert from 'node:assert/strict';

const fakeDocument = () => {
  const on = new Map();
  return {
    hidden: false, fullscreenElement: {},
    addEventListener: (t, fn) => on.set(t, [...(on.get(t) ?? []), fn]),
    removeEventListener: (t, fn) => on.set(t, (on.get(t) ?? []).filter((f) => f !== fn)),
    fire(t) { for (const fn of on.get(t) ?? []) fn(); },
    count: (t) => (on.get(t) ?? []).length,
  };
};

const rig = async () => {
  const doc = fakeDocument();
  globalThis.document = doc;
  const { onScreenExit } = await import(`../../../js/ui/fullscreen/screen.js?${Math.random()}`);
  let ours = true;
  const returned = [];
  const off = onScreenExit({ isOurs: () => ours, capture: () => 'view', leave: () => { ours = false; }, onReturn: (v) => returned.push(v) });
  const exit = () => { doc.fullscreenElement = null; doc.fire('fullscreenchange'); };
  const hide = (hidden) => { doc.hidden = hidden; doc.fire('visibilitychange'); };
  return { doc, off, exit, hide, returned };
};

test('a screen ended by a tab switch settles once the tab shows again', async (t) => {
  const r = await rig();
  t.after(() => { delete globalThis.document; });
  r.exit();
  r.hide(true);
  assert.deepEqual(r.returned, [], 'nothing while it is behind');
  r.hide(false);
  assert.deepEqual(r.returned, ['view'], 'the view held as the screen ended comes back');
  r.hide(true); r.hide(false);
  assert.equal(r.returned.length, 1, 'once');
  r.off();
  assert.equal(r.doc.count('visibilitychange') + r.doc.count('fullscreenchange'), 0, 'the unsubscribe takes both listeners');
});

test('an exit long before a later tab switch (Escape) settles nothing; one while hidden does', async (t) => {
  const r = await rig();
  t.after(() => { delete globalThis.document; });
  r.exit();
  const real = Date.now;
  Date.now = () => real() + 5000;
  try { r.hide(true); r.hide(false); } finally { Date.now = real; }
  assert.deepEqual(r.returned, [], 'Escape, then later a switch: the view stays as the user left it');

  const s = await rig();
  s.hide(true);
  s.exit();
  s.hide(false);
  assert.deepEqual(s.returned, ['view'], 'ended while already behind: settled on return');
});

test('the tab going behind while on the screen leaves it at once, and settles on return', async (t) => {
  const r = await rig();
  t.after(() => { delete globalThis.document; });
  let left = 0;
  const off = (await import('../../../js/ui/fullscreen/screen.js')).onScreenExit({ isOurs: () => left === 0, capture: () => 'held', leave: () => { left++; }, onReturn: (v) => r.returned.push(v) });
  r.hide(true);
  assert.equal(left, 1, 'left as the tab hid, before the browser ended the screen');
  r.exit();
  assert.equal(left, 1, 'the late screen end leaves nothing twice');
  r.hide(false);
  assert.ok(r.returned.includes('held'));
  off();
});
