// The OS fullscreen beside a docked chat (browser/js/ui/motion/flip.js glideFrom): the window grows by the browser's
// own toolbar band while the frame still glides to the window, and the frame takes that growth at once — no empty band
// of page under it — then lands where the fullscreen rule puts it, the canvas not moving as the glide lets go.
import { test, expect } from '@playwright/test';
import { gotoApp, holdClock } from '../../../helpers/boot.js';
import { openChatPanel } from '../../../helpers/chat.js';

const W = 1440, H = 780, BAND = 120;   // the window before the switch, and the toolbar band the switch takes back
test.use({ viewport: { width: W, height: H } });

// Headless Chromium refuses the Fullscreen API: a stand-in grants it, so the layer runs its 'screen' kind.
const grantFullscreen = () => {
  let full = null;
  Object.defineProperty(Document.prototype, 'fullscreenElement', { configurable: true, get: () => full });
  Element.prototype.requestFullscreen = async function grant() { full = this; document.dispatchEvent(new Event('fullscreenchange')); };
  Document.prototype.exitFullscreen = async () => { full = null; document.dispatchEvent(new Event('fullscreenchange')); };
};

// Every frame's window height, frame box and canvas box, from the click until `ms` later.
const recordFrames = (ms) => {
  const box = (el) => { const r = el.getBoundingClientRect(); return { left: r.left, top: r.top, right: r.right, bottom: r.bottom }; };
  const t0 = performance.now();
  window.__frames = [];
  const tick = () => {
    const vp = document.getElementById('canvas-viewport');
    window.__frames.push({ t: performance.now() - t0, ih: innerHeight, fs: document.body.classList.contains('fullscreen-mode'),
      flying: vp.classList.contains('flip-active'), vp: box(vp), cv: box(vp.querySelector('canvas')) });
    if (performance.now() - t0 < ms) requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
};

// The page's clock (its timers, rAF and performance.now) and the CSS timeline held together, so the switch lands
// mid-glide at a known instant however loaded the machine is, then both run on at the real pace the glide lands at.
const motionRate = async (page) => {
  const cdp = await page.context().newCDPSession(page);
  await cdp.send('Animation.enable');
  return (playbackRate) => cdp.send('Animation.setPlaybackRate', { playbackRate });
};

test('the OS switch growing the window mid-glide leaves no band under the frame, and no jump', async ({ page }) => {
  await page.addInitScript(grantFullscreen);
  await page.clock.install();
  await gotoApp(page);
  await page.evaluate(() => window.stencil.blank('#88aaff', { size: { width: 1600, height: 1000 } }));
  await openChatPanel(page);
  await expect(page.locator('#chat-panel')).toHaveClass(/chat-dock-left/);
  await page.waitForFunction(() => document.getElementById('chat-panel').getAnimations().every((a) => a.playState === 'finished'));

  await holdClock(page);
  const cssRate = await motionRate(page);
  await cssRate(0);
  await page.evaluate(recordFrames, 2500);
  await page.locator('#fullscreen-toggle').click();
  // The click's double-click window, frame by frame until the glide takes off, then four frames of its flight.
  const flying = () => page.evaluate(() => document.getElementById('canvas-viewport').classList.contains('flip-active'));
  for (let i = 0; i < 60 && !(await flying()); i++) await page.clock.runFor(16);
  expect(await flying(), 'the glide takes off').toBe(true);
  await page.clock.runFor(64);
  // Listened after the glide's own, so once it has run the glide has seen the growth.
  await page.evaluate(() => addEventListener('resize', () => { window.__grew = true; }, { once: true }));
  await page.setViewportSize({ width: W, height: H + BAND });
  await page.waitForFunction(() => window.__grew === true);
  await page.clock.runFor(32);
  // CSS first: the landing timer then fires no earlier than the flight it clears ends.
  await cssRate(1);
  await page.clock.resume();
  await page.waitForFunction(() => window.__frames.at(-1).t >= 2500, null, { timeout: 10_000 });
  const frames = await page.evaluate(() => window.__frames);

  const grown = frames.filter((f) => f.fs && f.ih === H + BAND);
  expect(grown[0]?.flying, 'the switch grew the window mid-glide').toBe(true);
  expect(frames.filter((f) => f.fs && f.flying && f.ih === H).length, 'glide frames before the switch').toBeGreaterThan(0);
  // The glide's own remaining flight is the only gap the growth may leave, never the band the window gained.
  const flown = frames.filter((f) => f.fs && f.ih === H).at(-1);
  const band = Math.max(...grown.map((f) => f.ih - f.vp.bottom));
  expect(band, 'px of page under the frame after the window grew').toBeLessThanOrEqual(Math.max(1, flown.ih - flown.vp.bottom + 1));
  expect(grown.at(-1).ih - grown.at(-1).vp.bottom, 'the frame reaches the window\'s foot').toBeLessThanOrEqual(1);

  const landed = grown.findIndex((f) => !f.flying);
  expect(landed, 'the glide ends').toBeGreaterThan(0);
  const [before, after, last] = [grown[landed - 1].cv, grown[landed].cv, grown.at(-1).cv];
  for (const k of ['left', 'top', 'right', 'bottom']) {
    expect(Math.abs(after[k] - before[k]), `canvas ${k} as the glide lets go`).toBeLessThanOrEqual(1);
    expect(Math.abs(last[k] - after[k]), `canvas ${k} once settled`).toBeLessThanOrEqual(1);
  }
});
