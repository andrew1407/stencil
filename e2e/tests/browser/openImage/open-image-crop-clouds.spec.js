// Open Image's crop ratio row in motion: switching to or from Custom animates its own field
// group, and disabling Crop scatters a cloud sized to the changed control, never the whole row
// or the Incognito row under it.
import { test, expect } from '@playwright/test';
import { pngFile } from '../../../helpers/png.js';
import {
  sizeRow, customGroup, toggle, chooseRatio, openModal,
} from '../../../helpers/openImage.js';
import { stillBoxes } from '../../../helpers/boot.js';

// Every cloud host the page adds from here on, measured as it is added and on each frame it lives:
// none is missed for being brief, and `live` falls to 0 once each one is gone.
const watchClouds = (page) => page.evaluate(() => {
  const rec = (window.__e2eClouds = { seen: 0, live: 0, maxBottom: 0, maxWidth: 0 });
  const hosts = new Set();
  let looping = false;
  const measure = () => {
    for (const h of hosts) {
      if (!h.isConnected) { hosts.delete(h); continue; }
      const b = h.getBoundingClientRect();
      rec.maxBottom = Math.max(rec.maxBottom, b.bottom);
      rec.maxWidth = Math.max(rec.maxWidth, b.width);
    }
    rec.live = hosts.size;
    looping = hosts.size > 0;
    if (looping) requestAnimationFrame(measure);
  };
  window.__e2eCloudWatch?.disconnect();   // one watch at a time: a re-arm replaces the last
  window.__e2eCloudWatch = new MutationObserver((records) => {
    const added = records.flatMap((r) => [...r.addedNodes]).filter((n) => n.nodeType === 1);
    const fresh = added.flatMap((n) => [n, ...n.querySelectorAll('.disintegrate-host')]).filter((n) => n.matches('.disintegrate-host'));
    if (!fresh.length) return;
    for (const h of fresh) hosts.add(h);
    rec.seen += fresh.length;
    if (looping) return;
    measure();
  }).observe(document.body, { childList: true, subtree: true });
});
// Resolves once a cloud has come and every one has gone, with what was measured.
const cloudsDone = async (page) => {
  const read = () => page.evaluate(() => window.__e2eClouds);
  await expect.poll(async () => { const r = await read(); return r.seen > 0 && r.live === 0; }, { message: 'a cloud came and went' }).toBe(true);
  return read();
};

// Switching to/from Custom used to be a plain display toggle — no cloud of its own, unlike
// every other arrival/departure in this dialog (user report).
test('switching to/from Custom animates its own field group, not just the row', async ({ page }) => {
  await openModal(page);
  await page.setInputFiles('#open-image-file', pngFile(600, 800, 'tall.png'));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await toggle(page).check();
  await expect(sizeRow(page)).toBeVisible();

  const switchTo = async (val) => {
    await watchClouds(page);
    await page.evaluate((v) => {
      const wrap = document.getElementById('open-image-crop-size').closest('.cs-dd');
      wrap.querySelector('.accent-dd-trigger').click();
      const menu = document.querySelector('.accent-dd-menu:not([hidden])');
      menu.querySelector(`.accent-dd-opt[data-value="${v}"]`).click();
    }, val);
    await cloudsDone(page);
  };

  await switchTo('custom');
  await expect(customGroup(page)).toBeVisible();
  await switchTo('page');
  await expect(customGroup(page)).toBeHidden();
});

// The row's cloud covers its own control only: carrying the Custom fields along made a box tall
// enough to scatter over the Incognito row under it (user report).
test('disabling Crop while Custom is picked keeps its cloud off the Incognito row', async ({ page }) => {
  await openModal(page);
  await page.setInputFiles('#open-image-file', pngFile(600, 800, 'tall.png'));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await toggle(page).check();
  await expect(sizeRow(page)).toBeVisible();
  await chooseRatio(page, 'Custom');
  await expect(customGroup(page)).toBeVisible();
  await stillBoxes(page, '#open-image-modal-overlay');   // the arrival settles before the disable under test

  await watchClouds(page);
  const incogTop = await page.evaluate(() => {
    const top = document.getElementById('open-image-incognito-row').getBoundingClientRect().top;
    document.getElementById('open-image-crop-toggle').click();
    return top;
  });
  const { maxBottom } = await cloudsDone(page);
  expect(maxBottom - incogTop).toBeLessThanOrEqual(4);
});

// The cloud is sized to the changed control, not the row — a plain <div> fills its container and
// spanned the whole modal (user report).
test('disabling Crop scatters a cloud no wider than the selector, not the whole row', async ({ page }) => {
  await openModal(page);
  await page.setInputFiles('#open-image-file', pngFile(600, 800, 'tall.png'));
  await expect(page.locator('#open-image-crop-row')).toBeVisible({ timeout: 10_000 });
  await toggle(page).check();
  await expect(sizeRow(page)).toBeVisible();
  await stillBoxes(page, '#open-image-modal-overlay');

  await watchClouds(page);
  const ctrlWidth = await page.evaluate(() => {
    const width = document.querySelector('#open-image-crop-size-row .oi-crop-size').getBoundingClientRect().width;
    document.getElementById('open-image-crop-toggle').click();
    return width;
  });
  const { maxWidth } = await cloudsDone(page);
  expect(maxWidth).toBeLessThanOrEqual(ctrlWidth + 2);
});
