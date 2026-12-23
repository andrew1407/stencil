// Browser-app boot helpers. The app is driven through its `window.stencil` scripting
// facade (browser/js/console/stencilApi.js) — the same core methods the toolbar uses —
// so tests never click through brittle UI. `window.stencil` is defined right after the
// `stencil:ready` event in browser/js/index.js, so its presence is the readiness gate.
import { expect } from '@playwright/test';
import { APP_URL, SITE_URL } from './config.js';

/** @typedef {import('../../browser/js/console/stencilApi.js').Stencil} Stencil */
/** @typedef {Window & { stencil?: Stencil }} StencilWindow */

export { APP_URL, SITE_URL };

// A 1×1 PNG as a data: URL — a trivially loadable image for deep-link / handoff paths.
export const PNG_DATA_URL =
  'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==';

// `motion` seeds ui/motion/motionPrefs.js before first paint (prePaintTheme.js stamps <html
// data-motion>), so 'none' means no entrance ever starts; motion specs must not pass it.
// `search` is a launch query (`?key=value`, contracts/launch/launch-uri.md).
export async function gotoApp(page, { search = '', hash = '', motion = '' } = {}) {
  await watchPageErrors(page);
  await page.addInitScript((m) => {
    try {
      localStorage.clear();
      sessionStorage.removeItem('drawingApp_tabLook');   // the tab's own look, which outlives the shared store
      if (m) localStorage.setItem('drawingApp_motion', JSON.stringify({ mode: m }));
    } catch { /* blocked */ }
  }, motion);
  await page.goto(APP_URL + search + hash);
  await page.waitForFunction(() => !!(/** @type {StencilWindow} */ (window).stencil), null, { timeout: 15_000 });
  return page;
}

// An uncaught exception or a CSP violation on the page fails the running test (softly, so the
// spec still reports its own first failure). A violation is rethrown from a fresh task so it
// arrives as a `pageerror` too.
const watched = new WeakSet();
export async function watchPageErrors(page) {
  if (watched.has(page)) return;
  watched.add(page);
  page.on('pageerror', (err) => expect.soft(String(err?.stack || err), 'an uncaught error on the page').toBe(''));
  await page.addInitScript(() => document.addEventListener('securitypolicyviolation', (e) => {
    setTimeout(() => { throw new Error(`CSP violation: ${e.violatedDirective} blocked ${e.blockedURI || '(inline)'}`); });
  }));
}

// Returns the modal rows plus the row of the project that is NOT active — clicking the
// active row only closes the list.
export async function seedProjectsAndOpenList(page, { extra = 0 } = {}) {
  await page.evaluate(async (n) => {
    await window.stencil.blank('#ffffff', { size: { width: 200, height: 150 } });
    window.stencil.newEditor();
    await window.stencil.blank('#000000', { size: { width: 200, height: 150 } });
    for (let i = 0; i < n; i++) {
      window.stencil.newEditor();
      await window.stencil.blank('#ff0000', { size: { width: 200, height: 150 } });
    }
  }, extra);
  await page.locator('#projects-btn').click();
  const rows = page.locator('.project-row[data-id]');
  await expect(rows).toHaveCount(2 + extra, { timeout: 5000 });
  // The dialog flies in from its toolbar icon (base.js modalFromIcon, ~0.5s): geometry
  // read — or a tap aimed — mid-flight is scaled toward the icon, so wait it out.
  await settleModalAnimations(page, 'projects-modal-overlay');
  const idx = await rows.evaluateAll((els) => els.findIndex((e) => !e.classList.contains('project-active')));
  expect(idx, 'an inactive project row exists').toBeGreaterThanOrEqual(0);
  return { rows, target: rows.nth(idx) };
}

// The modal's open flight (modalFromIcon) scales the dialog out of its toolbar icon, so any
// box measured while it runs is mid-flight.
export const settleModalAnimations = (page, overlayId) => page.waitForFunction((oid) => {
  const overlay = document.getElementById(oid);
  if (!overlay || !overlay.classList.contains('modal-open')) return false;
  const box = overlay.querySelector('.app-modal') || overlay.firstElementChild;
  if (!box) return false;
  const anims = overlay.getAnimations({ subtree: true });
  if (anims.length) return anims.every((a) => a.playState === 'finished');
  // The flight may not have STARTED yet, so with no animation live accept only a box whose
  // on-screen rect matches its untransformed layout size.
  const r = box.getBoundingClientRect();
  return Math.abs(r.width - box.offsetWidth) < 1 && Math.abs(r.height - box.offsetHeight) < 1;
}, overlayId, { timeout: 5000 });

// Assert a modal overlay is open — the app adds `.modal-open` to `#<name>-modal-overlay`.
export async function expectModalOpen(page, overlayId) {
  await expect(page.locator(`#${overlayId}`)).toHaveClass(/modal-open/, { timeout: 5000 });
}

export const serverProjectIds = (page) =>
  page.evaluate(async () => (await window.stencil.serverProjects()).map((r) => r.id));

// A client's local `current.id` can differ from the server id, so a fresh project is named by
// diffing the server set against a pre-create snapshot; null if none appears within `timeout` ms.
export async function waitForNewServerProjectId(page, baseline, { timeout = 15_000 } = {}) {
  let fresh = null;
  const seen = async () => (fresh = (await serverProjectIds(page)).find((id) => !baseline.has(id)) ?? null);
  await expect.poll(seen, { timeout }).not.toBeNull().catch(() => {});
  return fresh;
}

// Waiting on the page holding still instead of on the clock. `stillBoxes`: under `root` no finite animation
// or transition runs, no dust cloud is in the document, and every box sits where it sat, for `frames`
// frames in a row. `stillScroll`: `root`'s scroll position and scroll room unchanged as long. A pause in
// a motion longer than `frames` (a stagger's gap, a timer) is a condition of its own, waited on where it is.

// One frame's look at `root`, in the page; the same look `frames` times in a row ends the wait.
const stillFor = ({ root, kind, key, frames }) => {
  const el = root === 'document' ? document.scrollingElement : document.querySelector(root);
  if (!el) return false;
  let snap;
  if (kind === 'scroll') snap = `${el.scrollLeft},${el.scrollTop},${el.scrollWidth},${el.scrollHeight}`;
  else if (el.getAnimations({ subtree: true }).some((a) => a.playState === 'running'
    && a.effect?.getComputedTiming().endTime !== Infinity)) snap = `moving ${performance.now()}`;
  else {
    const box = (n) => { const r = n.getBoundingClientRect(); return `${r.x},${r.y},${r.width},${r.height}`; };
    snap = `${[el, ...el.querySelectorAll('*')].map(box).join('|')}|${document.querySelectorAll('.disintegrate-host').length}`;
  }
  const seen = (window.__e2eStill ??= {});
  if (seen[key]?.snap !== snap) { seen[key] = { snap, n: 0 }; return false; }
  return ++seen[key].n >= frames;
};

const watch = async (page, root, kind, { frames = 10, timeout = 10_000 } = {}) => {
  const key = `${kind} ${root}`;
  await page.evaluate((k) => { delete window.__e2eStill?.[k]; }, key);
  await page.waitForFunction(stillFor, { root, kind, key, frames }, { polling: 'raf', timeout });
};

export const stillBoxes = (page, root, opts) => watch(page, root, 'boxes', opts);
export const stillScroll = (page, root = 'document', opts) => watch(page, root, 'scroll', opts);

// What came and went on a page, written down by a MutationObserver as each change lands, so a state true
// only for a moment (a spin class, a flight's canvas, a row mid-slide) is still on record when a test looks.
// `added`: selectors whose newly added nodes are counted, and the most animations one carried as it landed.
// `classes`: [selector, class] pairs, each counted once per element that ever wore the class.
export const watchSeen = (page, { added = [], classes = [] } = {}) => page.evaluate(({ added, classes }) => {
  const rec = { added: {}, animated: {}, classes: {} };
  for (const sel of added) { rec.added[sel] = 0; rec.animated[sel] = 0; }
  const wore = classes.map(([sel, cls]) => ({ sel, cls, key: `${sel}|${cls}`, els: new WeakSet() }));
  for (const w of wore) rec.classes[w.key] = 0;
  const mark = (el, had) => {
    for (const w of wore) {
      if ((had(w.cls) || el.classList.contains(w.cls)) && el.matches(w.sel) && !w.els.has(el)) { w.els.add(el); rec.classes[w.key] += 1; }
    }
  };
  window.__e2eSeenWatch?.disconnect();
  window.__e2eSeen = rec;
  window.__e2eSeenWatch = new MutationObserver((records) => {
    for (const r of records) {
      if (r.type === 'attributes') { mark(r.target, (c) => (r.oldValue ?? '').split(/\s+/).includes(c)); continue; }
      for (const n of r.addedNodes) {
        if (n.nodeType !== 1) continue;
        for (const el of [n, ...n.querySelectorAll('*')]) {
          mark(el, () => false);
          for (const sel of added) {
            if (!el.matches(sel)) continue;
            rec.added[sel] += 1;
            rec.animated[sel] = Math.max(rec.animated[sel], el.getAnimations().length);
          }
        }
      }
    }
  });
  window.__e2eSeenWatch.observe(document.documentElement,
    { childList: true, subtree: true, attributes: true, attributeFilter: ['class'], attributeOldValue: true });
}, { added, classes });

export const seen = (page) => page.evaluate(() => window.__e2eSeen);

// Waits until `pick(record)` holds, the record read again on each poll.
export const expectSeen = (page, pick, message) => expect.poll(async () => pick(await seen(page)), { message }).toBe(true);

// Stops the installed page clock (page.clock.install) a second on, firing what falls due on the way:
// from then its timers, rAF and performance.now move only by runFor, until page.clock.resume().
export const holdClock = async (page) => page.clock.pauseAt(await page.evaluate(() => Date.now() + 1000));
