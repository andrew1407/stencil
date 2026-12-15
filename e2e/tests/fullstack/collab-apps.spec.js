// Full-stack collaboration across the apps: one server project shared by a browser tab, a desktop window
// (its driver's console, helpers/desktop/driver.js) and a CLI console. The browser creates it with a line;
// the desktop and the console each connect with a token, see it listed, fetch it with that line, add one
// of their own with sync on, and every client ends holding all three.
import { test, expect, describeStack, connectPage, openLinked } from '../../helpers/server/stack.js';
import { watchServer } from '../../helpers/server/traffic.js';
import { solidPng } from '../../helpers/png.js';
import { SERVER_URL, bearer } from '../../helpers/server/api.js';
import { openDesktop, desktopAvailable } from '../../helpers/desktop/driver.js';
import { openConsole } from '../../helpers/cli/session.js';
import { cliAvailable } from '../../helpers/cli/run.js';
import { mkdirSync } from 'node:fs';

const SYNC = { timeout: 30_000, intervals: [250, 500, 1000] };

describeStack('collaboration across the apps', () => {
  test.skip(!desktopAvailable() || !cliAvailable(), 'build the CLI and the desktop driver (stencil_pair_driver)');

  test('a browser\'s server project is fetched, edited and synced back by a desktop and a CLI', async ({ browser, request, token }, testInfo) => {
    test.setTimeout(180_000);
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    const traffic = await watchServer(page);
    await connectPage(page, token);
    const name = `apps-${Date.now().toString(36)}`;
    const dataUrl = `data:image/png;base64,${solidPng(320, 240).toString('base64')}`;
    const id = await openLinked(page, traffic, { dataUrl, name });
    await page.evaluate(() => window.stencil.setLines([{ points: [{ x: 20, y: 20 }, { x: 120, y: 20 }] }], { mode: 'combine' }));
    // The server's own count, so a fetch never races the browser's debounced push.
    const serverLines = async () => {
      const r = await request.get(`${SERVER_URL}/projects/${id}`, { headers: bearer(token) });
      return (await r.json()).layout?.lines?.length ?? 0;
    };
    await expect.poll(serverLines, { ...SYNC, message: 'the browser\'s line lands on the server' }).toBe(1);
    const browserLines = () => page.evaluate(() => window.stencil.lines.length);

    const desktop = await openDesktop();
    const dir = testInfo.outputPath('cli');
    mkdirSync(dir, { recursive: true });
    const cli = openConsole(dir);
    try {
      const say = async (line) => (await desktop.ask({ cmd: 'console', line })).said.join('\n');
      await say(`connect ${SERVER_URL} ${token}`);
      await expect.poll(() => say('projects'), { ...SYNC, message: 'the desktop lists it' }).toContain(name);
      await say(`fetch ${name}`);
      await expect.poll(async () => (await desktop.ask({ cmd: 'state' })).lines, { ...SYNC, message: 'the desktop opens its line' }).toBe(1);
      await say('sync on');
      await desktop.ask({ cmd: 'draw', y: 60 });
      await expect.poll(serverLines, { ...SYNC, message: 'the desktop\'s line lands on the server' }).toBe(2);
      await expect.poll(browserLines, { ...SYNC, message: 'the desktop\'s line reaches the browser' }).toBe(2);

      let from = cli.mark();
      cli.send(`/connect ${SERVER_URL} ${token}`);
      await cli.until(/connected to /, { nudge: false, from });
      from = cli.mark();
      cli.send('/projects');
      await cli.until(new RegExp(name), { nudge: false, from });
      cli.send(`/fetch ${name}`);
      expect(await cli.lines(dir, 2), 'the console opens both lines').toBe(2);
      cli.send('/sync on');
      cli.send('/script @line (20, 100) (120, 100)');
      await expect.poll(serverLines, { ...SYNC, message: 'the console\'s line lands on the server' }).toBe(3);
      await expect.poll(browserLines, { ...SYNC, message: 'the console\'s line reaches the browser' }).toBe(3);
      await expect.poll(async () => (await desktop.ask({ cmd: 'state' })).lines, { ...SYNC, message: 'and the desktop' }).toBe(3);
    } finally {
      await Promise.allSettled([desktop.close(), cli.close(), ctx.close()]);
    }
  });
});
