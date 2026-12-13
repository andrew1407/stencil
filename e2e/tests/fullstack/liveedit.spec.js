// Full-stack LIVE update: client A opens a server-linked project, a peer edits that project on
// the server, and A receives the project-event over its live feed and auto-reloads
// (the remote sync controller's onServerProjectEvent → reloadRemoteActive) with no user action.
// The peer is a REST writer, which drives the same server event path a second browser would.
import { test, expect, describeStack, connectPage, openLinked } from '../../helpers/server/stack.js';
import { PNG_DATA_URL } from '../../helpers/boot.js';
import { bearer, SERVER_URL } from '../../helpers/server/api.js';
import { watchServer } from '../../helpers/server/traffic.js';

describeStack('live update propagation', () => {
  test('A auto-reloads a peer\'s server-side edit', async ({ page, request, token }) => {
    test.slow();
    await page.clock.install();   // runFor below moves the page's clock past its self-echo window
    const traffic = await watchServer(page);
    await connectPage(page, token);

    // A opens a server-LINKED project (uploading the original image so the live reload has bytes
    // to re-fetch), by its server id; it starts with zero lines.
    const projectId = await openLinked(page, traffic, { dataUrl: PNG_DATA_URL, name: 'live.png' });
    const size = await page.evaluate(() => window.stencil.imageSize);
    expect(await page.evaluate(() => window.stencil.lines.length)).toBe(0);

    // A peer edits the project on the server: replace the layout with TWO lines, guarded
    // by the current version. This publishes a project-event 'updated' on A's live feed.
    await page.clock.runFor(300);   // past the self-echo window of that write
    const cur = await (await request.get(`${SERVER_URL}/projects/${projectId}`, { headers: bearer(token) })).json();
    const peerLayout = {
      imageWidth: size.width, imageHeight: size.height,
      lines: [
        { points: [{ x: 1, y: 1 }, { x: 5, y: 5 }], color: '#ff0000' },
        { points: [{ x: 2, y: 2 }, { x: 6, y: 6 }], color: '#00ff00' },
      ],
    };
    const put = await request.put(`${SERVER_URL}/projects/${projectId}`, {
      headers: bearer(token), data: { layout: peerLayout, version: cur.project.version },
    });
    expect(put.ok()).toBeTruthy();

    // A pulls the peer's change live — its canvas now shows the peer's two lines,
    // with no local action taken.
    await expect.poll(
      async () => page.evaluate(() => window.stencil.lines.length),
      { timeout: 15_000, message: 'A should auto-reload the peer\'s 2-line layout' },
    ).toBe(2);
  });
});
