// The fullstack specs' one setup: a `test` holding a fresh session token, a describe block that skips
// without the backing stack, a page booted and connected to the server, and a picture opened as a new
// server-linked project whose creation has landed.
import { test as base, expect } from '@playwright/test';
import { gotoApp, serverProjectIds, waitForNewServerProjectId } from '../boot.js';
import { issueToken, SERVER_URL, stackEnabled } from './api.js';
import { originalUpload } from './traffic.js';

export { expect };

export const test = base.extend({
  token: async ({ request }, use) => { await use(await issueToken(request)); },
});

/** Every test in the block skips unless E2E_STACK=1 brought the stack up (its hooks with them). */
export function describeStack(title, body) {
  test.describe(title, () => {
    test.skip(!stackEnabled, 'requires the backing stack (E2E_STACK=1)');
    body();
  });
}

/** Boots the app on `page` and connects it to the server with `token`; resolves the page. */
export async function connectPage(page, token) {
  await gotoApp(page);
  await page.evaluate(async ({ url, token }) => { await window.stencil.connect({ url, token }); }, { url: SERVER_URL, token });
  return page;
}

/** Opens `dataUrl` as a new project linked to the server; resolves its server id once the
 *  creation's own writes (the project, its original) landed, as `traffic` counts them. */
export async function openLinked(page, traffic, { dataUrl, name }) {
  const baseline = new Set(await serverProjectIds(page));
  await page.evaluate(async ({ url, dataUrl, name }) => {
    await window.stencil.load(dataUrl, { address: url, name });
  }, { url: SERVER_URL, dataUrl, name });
  const projectId = await waitForNewServerProjectId(page, baseline);
  expect(projectId, 'the linked project exists on the server').toBeTruthy();
  await traffic.settled(originalUpload(projectId), 'the creation\'s own writes land');
  return projectId;
}
