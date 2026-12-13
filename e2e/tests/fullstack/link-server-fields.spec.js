// A launch link naming a project on a saved server opens it, but the project fields it carries
// (expiry, description, keywords, colour) stay in this editor: none is written to the server, where
// it would change the project for every collaborator (an `expire=day` would have the sweep delete it).
import { test, expect, describeStack } from '../../helpers/server/stack.js';
import { APP_URL } from '../../helpers/boot.js';
import { bearer, createProject, SERVER_URL } from '../../helpers/server/api.js';
import { solidPng } from '../../helpers/png.js';
import { watchServer } from '../../helpers/server/traffic.js';

describeStack('a link over a server project', () => {
  test('opens it and pushes none of its project fields to the server', async ({ page, request, token }) => {
    const created = await createProject(request, token, {
      name: 'shared', description: 'kept', keywords: ['kept'],
      originalContent: `data:image/png;base64,${solidPng(64, 48).toString('base64')}`,
    });
    const id = created.id ?? created.project?.id;
    const read = async () => (await (await request.get(`${SERVER_URL}/projects/${id}`, { headers: bearer(token) })).json()).project;
    const before = await read();

    await page.clock.install();
    const traffic = await watchServer(page);
    await page.addInitScript((entries) => {
      if (sessionStorage.getItem('seeded')) return;
      sessionStorage.setItem('seeded', '1');
      localStorage.clear();
      for (const [k, v] of Object.entries(entries)) localStorage.setItem(k, v);
    }, { drawingApp_servers: JSON.stringify([{ url: SERVER_URL, token }]), drawingApp_autoConnectServers: '1' });
    const link = `#server=${encodeURIComponent(SERVER_URL)}&id=${id}&expire=day&description=replaced`
      + '&keywords=replaced&color=%23ff0000';
    await page.goto(APP_URL + link);
    await page.waitForFunction(() => !!window.stencil, null, { timeout: 15_000 });
    await expect.poll(() => page.evaluate(() => window.stencil.imageSize?.width ?? 0),
      { timeout: 20_000, message: 'the linked project opens' }).toBe(64);
    // Every push debounce or upload timer the open armed fires, and whatever it started lands.
    await traffic.settled();
    await page.clock.runFor(3000);
    await traffic.settled();

    const after = await read();
    expect(after.expiresAt ?? 0).toBe(before.expiresAt ?? 0);
    expect(after.description).toBe('kept');
    expect(after.keywords).toEqual(['kept']);
    expect(after.color ?? '').toBe(before.color ?? '');
  });
});
