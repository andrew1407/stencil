// A toast comes and goes at the free area's left edge on every motion mode, where Dust's cloud flies:
// Sliding pours it out of that edge and back into it (the genie), Transition slides along it.
import { test, expect } from '@playwright/test';
import { gotoApp } from '../../helpers/boot.js';

const toast = (page, text) => page.evaluate((t) => document.querySelector('stencil-notifications').toast(t, 'ok'), text);
// Four in a row retire the oldest at once (MAX_VISIBLE 3): its leave plays now, not after its timer.
const retireOldest = (page) => page.evaluate(() => {
  const n = document.querySelector('stencil-notifications');
  for (const t of ['b', 'c', 'd']) n.toast(t, 'ok');
});

// The first toast's life, written down by a MutationObserver as each step starts (a microtask after the
// call that made it), so a pour that ends or an auto-hide timer that fires before the test looks loses nothing.
const watchFirst = (page) => page.evaluate(() => {
  const host = document.querySelector('stencil-notifications');
  const rec = (window.__e2eToast = { enter: null, landed: false, leave: null, enterFlights: 0, leaveFlights: 0 });
  let first = null, driven = false;
  const look = (cls) => {
    const has = (c) => cls.split(/\s+/).includes(c);
    if (rec.leave) return;
    if (has('notify-leaving')) {
      rec.leave = { anim: getComputedStyle(first).animationName, hidden: first.style.visibility === 'hidden' };
    } else if (has('genie-driven')) driven = true;
    else if (driven) rec.landed = true;
  };
  new MutationObserver((records) => {
    first ??= records.flatMap((r) => [...r.addedNodes]).find((n) => n.classList?.contains('notify-toast')) ?? null;
    if (first && !rec.enter) {
      rec.enter = { anim: getComputedStyle(first).animationName, driven: first.classList.contains('genie-driven') };
      driven = rec.enter.driven;
    }
    const shot = records.map((r) => (r.type === 'attributes' && r.target === first ? r.oldValue ?? '' : null));
    const after = (i) => shot.slice(i + 1).find((v) => v !== null) ?? first.className;
    let leftNow = false;   // a canvas added in the leave's own batch was appended by the same synchronous #dismiss
    records.forEach((r, i) => {
      for (const n of r.addedNodes) {
        if (n.classList?.contains('genie-flight')) rec[leftNow ? 'leaveFlights' : 'enterFlights'] += 1;
      }
      if (shot[i] === null) return;
      look(shot[i]);
      look(after(i));
      leftNow ||= !!rec.leave;
    });
  }).observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ['class'], attributeOldValue: true });
  return !!host;
});
const record = (page) => page.evaluate(() => window.__e2eToast);

test('under Sliding a toast pours out of the left edge and back into it', async ({ page }) => {
  await gotoApp(page, { motion: 'slide' });
  expect(await watchFirst(page)).toBe(true);
  await toast(page, 'a');
  await expect.poll(() => record(page)).toMatchObject({ enter: { driven: true }, landed: true });
  expect((await record(page)).enterFlights).toBeGreaterThan(0);
  await retireOldest(page);
  await expect.poll(() => record(page)).toMatchObject({ leave: { hidden: true } });   // the poured picture is the toast now
  await expect.poll(async () => (await record(page)).leaveFlights).toBeGreaterThan(0);
});

test('under Transition a toast slides in from the left edge and back out to it', async ({ page }) => {
  await gotoApp(page, { motion: 'transition' });
  expect(await watchFirst(page)).toBe(true);
  await toast(page, 'a');
  await expect.poll(() => record(page)).toMatchObject({ enter: { anim: 'notifySlideIn' } });
  await retireOldest(page);
  await expect.poll(() => record(page)).toMatchObject({ leave: { anim: 'notifySlideLeave', hidden: false } });
  const { enterFlights, leaveFlights } = await record(page);
  expect(enterFlights + leaveFlights).toBe(0);
});
