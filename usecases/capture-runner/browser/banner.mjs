// The main README's banner, usecases/docs/browser/img/app-themes.png: the browser app with the Stencil logo's
// frame open and its S traced as a line, photographed once per theme with every panel pinned where the first
// theme lays it, so the strips cut from them meet as one editor. The themes, letters and logo are banner.json.
//   node usecases/capture-runner/browser/banner.mjs
import fs from 'node:fs';
import path from 'node:path';
import { chromium, e2e } from '../lib/playwright.mjs';
import { loadCaptureConfig } from '../lib/captureConfig.mjs';
import { outDir, scratchDir } from '../lib/paths.mjs';
import { startAppServer, startMediaServer } from '../lib/servers.mjs';
import { settle, waitForAnimations } from '../lib/waits.mjs';
import { quantizePng } from '../lib/gifTools.mjs';

const config = loadCaptureConfig('banner');
const { APP_URL } = await e2e('helpers/config.js');
const view = config.get('viewport'), dpr = config.get('dpr'), logo = config.get('logo');
const letters = [...config.get('letters')], w = view.width / letters.length;

// No motion and a clean slate; the theme itself is switched on in the page, as a typed word does.
const seed = () => {
  try {
    localStorage.clear();
    localStorage.setItem('drawingApp_motion', JSON.stringify({ mode: 'none' }));
  } catch { /* blocked */ }
};

// The pointer rests this far down the canvas, on the logo's lower half: below the letters, over the picture.
const HOVER_DOWN = 0.62;

// Each theme's toolbar spreads its groups over the whole width, as a wider window would set them.
const FILL = '.controls { justify-content: space-between !important; }';

// The logo's panel and picture frame (common/icons/favicon.svg) without its S, which the app draws instead.
const LOGO = '<rect x="2" y="2" width="60" height="60" rx="13" fill="#2b2f3a"/><rect x="2.75" y="2.75" width="58.5"'
  + ' height="58.5" rx="12.25" fill="none" stroke="#7c3aed" stroke-width="1.5"/><rect x="12" y="12" width="40"'
  + ' height="40" rx="4" fill="#3a3f4b"/>';

// The picture: the canvas's own shape and size, so fitting it (opened at its full frame, no page-shape trim)
// fills the canvas, the square logo at its centre `logo.shown` px a side, whole in one strip.
async function framePicture(browser, dir, canvas) {
  const width = Math.round(canvas.width), height = Math.round(canvas.height), side = logo.shown;
  const x = (width - side) / 2, y = (height - side) / 2;
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}">`
    + `<rect width="${width}" height="${height}" fill="${logo.ground}"/>`
    + `<g transform="translate(${x} ${y}) scale(${side / 64})">${LOGO}</g></svg>`;
  const page = await browser.newPage({ viewport: { width, height } });
  await page.setContent(`<body style="margin:0">${svg}</body>`);
  await page.screenshot({ path: path.join(dir, 'frame.png') });
  await page.close();
  return { x, y, side, width, height };
}

// Where the first theme lays the editor out, the toolbar spread over the full width: the toolbar's and info
// bar's heights, each toolbar section's box inside the controls, and the canvas's size.
const measure = () => {
  const box = (sel) => document.querySelector(sel).getBoundingClientRect();
  const controls = box('.controls');
  const sections = [...document.querySelectorAll('.controls > .ctrl-section')].map((el) => {
    const b = el.getBoundingClientRect();
    return { left: b.left - controls.left, top: b.top - controls.top, width: b.width, height: b.height };
  });
  const viewport = box('.canvas-viewport');
  return { bar: box('stencil-toolbar').height, controls: controls.height, sections,
    info: box('stencil-image-info').height, section: box('.canvas-section').width,
    viewport: { width: viewport.width, height: viewport.height } };
};

// Another theme held to those places, so its toolbar, its canvas and its picture fall where the first's do.
const pin = (layout) => {
  const set = (el, css) => el && Object.assign(el.style, css);
  const px = (v) => `${v}px`;
  const fixed = (height) => ({ height: px(height), boxSizing: 'border-box', overflow: 'hidden' });
  set(document.querySelector('stencil-toolbar'), fixed(layout.bar));
  set(document.querySelector('.controls'), { ...fixed(layout.controls), position: 'relative', overflow: 'visible' });
  [...document.querySelectorAll('.controls > .ctrl-section')].forEach((el, i) => {
    const b = layout.sections[i];
    if (b) set(el, { position: 'absolute', margin: '0', boxSizing: 'border-box', left: px(b.left),
      top: px(b.top), width: px(b.width), height: px(b.height) });
  });
  set(document.querySelector('stencil-image-info'), fixed(layout.info));
  set(document.querySelector('.canvas-section'), { flex: 'none', width: px(layout.section) });
  set(document.querySelector('.canvas-viewport'), { flex: 'none', width: px(layout.viewport.width),
    height: px(layout.viewport.height) });
};

// One theme's photograph (a PNG data URL) with the picture open and fitted, the first drawing that picture to
// its canvas; the first theme (no `layout`) also returns where it laid the editor out. A second line is drawn
// and undone, so undo and redo stand enabled as mid-session; the pointer rests on the picture for coordinates.
async function photograph(browser, theme, picture, layout = null) {
  const context = await browser.newContext({ viewport: view, deviceScaleFactor: dpr, colorScheme: theme.scheme });
  try {
    const page = await context.newPage();
    await page.addInitScript(seed);
    await page.goto(APP_URL);
    await page.waitForFunction(() => !!window.stencil, null, { timeout: 15_000 });
    if (theme.show) {
      await page.evaluate((show) => { window.stencil.EasterEggs[`${show}Mode`] = true; }, theme.show);
      await page.waitForFunction(() => document.documentElement.hasAttribute('data-skin'));
      await waitForAnimations(page);
      await settle(config.get('settleMs'));
    }
    await page.addStyleTag({ content: FILL });
    if (layout) await page.evaluate(pin, layout);
    if (!picture.at) {
      const canvas = await page.evaluate(() => document.querySelector('.canvas-viewport').getBoundingClientRect()
        .toJSON());
      picture.at = await framePicture(browser, picture.dir, canvas);
    }
    const { x: x0, y: y0, side, width, height } = picture.at;
    const points = logo.points.map(([x, y]) => ({ x: x0 + (x * side) / 64, y: y0 + (y * side) / 64 }));
    await page.evaluate(async ([url, line, full]) => {
      await window.stencil.load(url, { name: 'Stencil', crop: full });
      window.stencil.setLines([line]);
      window.stencil.setLines([line, { ...line, points: line.points.slice(0, 2) }]);
      window.stencil.undo();
      window.stencil.apply({ showTooltip: false });
      window.stencil.zoomFit();
    }, [picture.url, { ...logo.line, points }, { x: 0, y: 0, width, height }]);
    const at = await page.evaluate((down) => {
      const b = document.querySelector('.canvas-viewport').getBoundingClientRect();
      return { x: b.left + b.width / 2, y: b.top + b.height * down };
    }, HOVER_DOWN);
    await page.mouse.move(at.x, at.y);
    await waitForAnimations(page);
    await settle(config.get('settleMs'));
    await page.evaluate(() => document.querySelectorAll('.notify-toast').forEach((t) => t.remove()));
    const measured = layout ? null : await page.evaluate(measure);
    const png = await page.screenshot({ animations: 'disabled' });
    return { src: `data:image/png;base64,${png.toString('base64')}`, layout: measured };
  } finally {
    await context.close();
  }
}

// The strips side by side, each its own photograph's slice blurred by `blurPx`, a rule between neighbours, a
// sharp letter on each.
const composite = (srcs, { width, height }) => {
  const cell = (src, i) => `<div class="strip" style="left:${i * w}px"><div class="shot" style="background-image:`
    + `url(${src});background-position:${-i * w}px 0"></div><span>${letters[i]}</span></div>`;
  return `<!DOCTYPE html><html><head><style>
    body{margin:0;background:#000}
    .banner{position:relative;width:${width}px;height:${height}px;overflow:hidden}
    .strip{position:absolute;top:0;width:${w}px;height:${height}px;overflow:hidden;
      display:flex;align-items:center;justify-content:center}
    .shot{position:absolute;inset:0;background-size:${width}px ${height}px;background-repeat:no-repeat;
      filter:blur(${config.get('blurPx')}px)}
    .strip+.strip::after{content:'';position:absolute;top:0;bottom:0;left:-1px;width:2px;background:#fff;
      box-shadow:-1px 0 0 rgba(0,0,0,.7),1px 0 0 rgba(0,0,0,.7)}
    span{position:relative;font:900 ${Math.round(height * 0.3)}px/1 'Helvetica Neue',Arial,sans-serif;color:#fff;
      text-shadow:0 2px 3px rgba(0,0,0,.6),0 6px 24px rgba(0,0,0,.75)}
  </style></head><body><div class="banner">${srcs.map(cell).join('')}</div></body></html>`;
};

const server = await startAppServer();
const dir = scratchDir('banner');
const media = await startMediaServer(dir, config.get('mediaPort'));
const browser = await chromium.launch();
try {
  console.log('app themes');
  const [first, ...rest] = config.get('themes'), picture = { dir, url: media.url('frame.png'), at: null };
  const lead = await photograph(browser, first, picture);
  const srcs = [lead.src];
  for (const theme of rest) srcs.push((await photograph(browser, theme, picture, lead.layout)).src);
  const page = await browser.newPage({ viewport: view, deviceScaleFactor: dpr });
  await page.setContent(composite(srcs, view));
  await page.evaluate(() => document.fonts.ready);
  const file = path.join(outDir(config.get('out')), `${config.get('name')}.png`);
  await page.locator('.banner').screenshot({ path: file });
  quantizePng(file);
  console.log(`  ${path.basename(file)} (${Math.round(fs.statSync(file).size / 1024)} KB)`);
} finally {
  await browser.close();
  media.stop();
  server.stop();
}
