// CLI ↔ browser direct pairing (contracts/pair): the real Zig binary's console and a real Chromium
// page trade invite and answer codes, open a WebRTC data channel (libdatachannel ↔ the browser's
// own), show the same verification code, and a line drawn on either side lands on the other; with
// a STUN address set, the CLI asks it and its invite carries what it saw.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { needsApps } from '../../helpers/pairing/setup.js';
import { openConsole } from '../../helpers/cli/session.js';
import { gotoApp } from '../../helpers/boot.js';
import { sdpOf } from '../../helpers/pairing/tabs.js';
import { startStun } from '../../helpers/ice.js';

const drawLine = (page, x) => page.evaluate((px) => window.stencil.applyLayout(
  { lines: [{ points: [{ x: px, y: 20 }, { x: px + 50, y: 120 }], color: '#ff0000' }] }, { mode: 'combine' }), x);
const lineCount = (page) => page.evaluate(() => window.stencil.lines.length);

test.describe('cli pairing', () => {
  needsApps(test, { desktop: false });

  test('the CLI joins a browser host by codes, follows it, and both sides see each other\'s lines', async ({ browser, hold }, testInfo) => {
    const dir = testInfo.outputPath();
    const host = await gotoApp(await (await browser.newContext()).newPage());
    const cli = hold(openConsole(dir));
    await host.evaluate(async () => {
      await window.stencil.blank('#ffffff', { size: { width: 400, height: 300 } });
      await window.stencil.pair.host();
    });
    const offer = await host.evaluate(() => window.stencil.pair.invite('edit'));
    cli.send(`/pair join ${offer}`);
    const [, answer] = await cli.until(/(STENCIL-ANSWER-1:\S+)/, { nudge: false });
    const [, shown] = await cli.until(/verification (\d{8})/, { nudge: false });
    const accepted = await host.evaluate((code) => window.stencil.pair.accept(code), answer);
    expect(accepted.verification).toBe(shown);
    await cli.until(/fetched .*\(sync on\)/);
    cli.send('/script @line (20, 20) (70, 120)');
    await expect.poll(() => lineCount(host), { timeout: 15_000 }).toBe(1);
    await drawLine(host, 200);
    expect(await cli.lines(dir, 2)).toBe(2);
    await host.evaluate(() => window.stencil.pair.leave());
    await cli.until(/pairing ended/);
  });

  test('a browser joins a CLI host by codes, opens its picture, and both sides see each other\'s lines', async ({ browser, hold }, testInfo) => {
    const dir = testInfo.outputPath();
    const guest = await gotoApp(await (await browser.newContext()).newPage());
    guest.on('dialog', (d) => d.accept());
    const cli = hold(openConsole(dir));
    cli.send('/blank 400 300 white');
    cli.send('/pair invite edit');
    const [, offer] = await cli.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false });
    const answer = await guest.evaluate((code) => window.stencil.pair.join(code), offer);
    cli.send(`/pair accept ${answer}`);
    const [, shown] = await cli.until(/answered — verification (\d{8})/, { nudge: false });
    await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 20_000 }).toBe('joined');
    expect(await guest.evaluate(() => window.stencil.pair.verification)).toBe(shown);
    await expect.poll(async () => {
      cli.send('/pair status');
      return guest.evaluate(() => window.stencil.imageSize?.width ?? 0);
    }, { timeout: 20_000 }).toBe(400);
    await drawLine(guest, 20);
    expect(await cli.lines(dir, 1)).toBe(1);
    cli.send('/script @line (200, 20) (250, 120)');
    await expect.poll(() => lineCount(guest), { timeout: 15_000 }).toBe(2);
    expect(await guest.evaluate(() => localStorage.getItem('drawingApp_servers') || '')).not.toContain('.pair.invalid');
    cli.send('/pair leave');
    await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout: 15_000 }).toBe('ended');
  });

  test('a CLI host with a STUN address asks it, its invite carries what it saw, and a browser joins', async ({ browser, hold }, testInfo) => {
    const stun = hold(await startStun());
    const guest = await gotoApp(await (await browser.newContext()).newPage());
    guest.on('dialog', (d) => d.accept());
    const cli = hold(openConsole(testInfo.outputPath()));
    cli.send(`/pair stun ${stun.url}`);
    cli.send('/blank 200 100 white');
    cli.send('/pair invite edit');
    const [, offer] = await cli.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false });
    expect(stun.asked).toBeGreaterThanOrEqual(1);
    // A code is gathered once, so a reply a loaded machine answers late is missed by it; a fresh invite gathers again.
    let sdp = await sdpOf(guest, offer);
    for (let fresh = 0; fresh < 3 && !sdp.includes('typ srflx'); fresh++) {
      const at = cli.mark();
      cli.send('/pair invite view');
      sdp = await sdpOf(guest, (await cli.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false, from: at }))[1]);
    }
    expect(sdp, 'an invite carries the srflx address the STUN responder saw').toContain('typ srflx');
    const answer = await guest.evaluate((code) => window.stencil.pair.join(code), offer);
    cli.send(`/pair accept ${answer}`);
    await expect.poll(async () => {
      cli.send('/pair status');
      return guest.evaluate(() => window.stencil.pair.status);
    }, { timeout: 20_000 }).toBe('joined');
    cli.send('/pair leave');
  });
});
