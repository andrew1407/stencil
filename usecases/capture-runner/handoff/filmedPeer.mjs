// The browser filmed beside the terminal pairing clips (config/cli.json `beside`): `uiHost` hosts the cat
// through its own Pairing window and lets the console in, `uiGuest` joins the console's invite under Join;
// each draws a line once paired. The screencast runs until the peer stops, kept as <dir>/<act>-cast/cast.json.
import fs from 'node:fs';
import path from 'node:path';
import { e2e } from '../lib/playwright.mjs';
import { given, sleep, taken } from './codes.mjs';
import { startCast } from '../lib/shot/cast.mjs';
import { pointerOnLoad } from '../lib/shot/pointer.mjs';
import { DEVICE, SHOWN_DEVICE, maskInPage } from '../lib/deviceName.mjs';

const { gotoApp } = await e2e('helpers/boot.js');
const OVERLAY = '#pair-modal-overlay';

// A page the size `look.viewport` names, a drawn pointer on it and a screencast from now on.
async function filmed(browser, dir, act, look, casts) {
  const context = await browser.newContext({ viewport: look.viewport, deviceScaleFactor: 2, colorScheme: 'dark' });
  await context.grantPermissions(['clipboard-read', 'clipboard-write']);
  await pointerOnLoad(context);
  await context.addInitScript(maskInPage, [DEVICE, SHOWN_DEVICE]);
  const page = await context.newPage();
  page.on('dialog', (d) => d.accept());
  await gotoApp(page);
  await page.evaluate(() => { window.stencil.darkTheme = true; window.stencil.apply({ showTooltip: false }); });
  // Folded: the picture is the subject, and the Pairing window opens as Ctrl+Alt+P opens it.
  await page.locator('#toggle-controls').click();
  await sleep(600);
  const castDir = path.join(dir, `${act}-cast`);
  casts.push({ castDir, page, cast: await startCast(page, castDir) });
  return page;
}

const press = async (page, selector, look) => {
  await page.locator(selector).first().click();
  await sleep(look.stepMs);
};
const paste = async (page, selector, code, look) => {
  await page.locator(selector).first().click();
  await sleep(look.stepMs);
  await page.locator(selector).first().fill(code);
};

// Picture pixels to the page's: the fitted picture sits centred at the largest scale that fits the canvas.
async function clickLine(page, points, look) {
  const box = await page.locator('#canvas').boundingBox();
  const { width, height } = await page.evaluate(() => window.stencil.imageSize);
  const k = Math.min(box.width / width, box.height / height);
  const at = (p) => [box.x + (box.width - width * k) / 2 + p.x * k, box.y + (box.height - height * k) / 2 + p.y * k];
  await page.evaluate(([c, w]) => { window.stencil.apply({ lineColor: c, thickness: w }); window.stencil.startDrawing(); }, [look.color, look.thickness]);
  for (const p of points) {
    await page.mouse.click(...at(p));
    await sleep(look.stepMs);
  }
  await page.evaluate(() => window.stencil.stopDrawing());
  await page.locator('#sel-deselect').click({ timeout: 1000 }).catch(() => {});
}

// Paired: the window closes, the shared picture what is left to see.
async function settleOnPicture(page, look) {
  await press(page, '#pair-close', look);
  await page.locator(`${OVERLAY}.modal-open`).waitFor({ state: 'detached', timeout: 5000 }).catch(() => {});
  await page.evaluate(() => window.stencil.zoomFit());
  await sleep(600);
}

export const FILMED_ACTS = {
  async uiHost({ browser, dir, look, timeoutMs, casts }) {
    const ui = look.ui;
    const page = await filmed(browser, dir, 'uiHost', ui, casts);
    const picture = `data:image/png;base64,${fs.readFileSync(look.picture).toString('base64')}`;
    await page.evaluate(([url, name]) => window.stencil.load(url, { name }), [picture, look.name]);
    await page.evaluate(() => window.stencil.zoomFit());
    await taken(dir, 'ready', 60 * 60_000);
    await page.evaluate(() => window.stencil.openWindow('pair'));
    await page.locator(`${OVERLAY}.modal-open`).waitFor({ timeout: timeoutMs });
    await press(page, '#pair-host-start', ui);
    await page.waitForFunction(() => window.stencil.pair.status === 'hosting', null, { timeout: timeoutMs });
    await press(page, '#pair-invite-new', ui);
    const out = page.locator('#pair-invites .pair-invite .pair-code-out').first();
    await page.waitForFunction((el) => el.value.length > 0, await out.elementHandle(), { timeout: timeoutMs });
    // An editor, so the console's own line reaches the host (an invite is a viewer's unless it says so).
    await page.evaluate(() => {
      const select = document.querySelector('#pair-invites select[data-invite-access]');
      select.value = 'edit';
      select.dispatchEvent(new Event('change', { bubbles: true }));
    });
    given(dir, 'offer', await out.inputValue());
    await paste(page, '#pair-invites .pair-invite .pair-answer', await taken(dir, 'answer', timeoutMs), ui);
    await press(page, '#pair-invites [data-act="accept"]', ui);
    await page.locator('#pair-guests .pair-guest-row').first().waitFor({ state: 'attached', timeout: timeoutMs });
    const fold = page.locator('#pair-guests-fold');
    if (await fold.getAttribute('aria-expanded') !== 'true') await press(page, '#pair-guests-fold', ui);
    await sleep(ui.holdMs);
    await settleOnPicture(page, ui);
    await page.waitForFunction(() => window.stencil.lines.length >= 1, null, { timeout: timeoutMs });
    await sleep(ui.holdMs);
    await clickLine(page, look.line.points, { ...ui, color: look.line.color, thickness: look.line.thickness });
    given(dir, 'drawn', '1');
  },
  async uiGuest({ browser, dir, look, timeoutMs, casts }) {
    const ui = look.ui;
    const page = await filmed(browser, dir, 'uiGuest', ui, casts);
    const offer = await taken(dir, 'hostInvite', 60 * 60_000);
    await page.evaluate(() => window.stencil.openWindow('pair'));
    await page.locator(`${OVERLAY}.modal-open`).waitFor({ timeout: timeoutMs });
    await press(page, `${OVERLAY} .oi-tab[data-tab="join"]`, ui);
    await paste(page, '#pair-offer-in', offer, ui);
    await press(page, '#pair-join', ui);
    await page.waitForFunction(() => document.getElementById('pair-answer-out')?.value.length > 0, null, { timeout: timeoutMs });
    given(dir, 'hostAnswer', await page.locator('#pair-answer-out').inputValue());
    await page.waitForFunction(() => window.stencil.pair.status === 'joined' && window.stencil.imageSize?.width > 0,
      null, { timeout: timeoutMs });
    await sleep(ui.holdMs);
    await settleOnPicture(page, ui);
    await sleep(ui.holdMs);
    await clickLine(page, look.line.points, { ...ui, color: look.line.color, thickness: look.line.thickness });
    given(dir, 'guestDrawn', '1');
  },
};

// Every cast stopped and written whole, for cliTerminal.mjs to set beside the terminal's frames.
export async function keepCasts(casts) {
  for (const { castDir, cast } of casts) {
    const { frames, end } = await cast.stop();
    fs.writeFileSync(path.join(castDir, 'cast.json'), JSON.stringify({ frames, end }));
  }
}
