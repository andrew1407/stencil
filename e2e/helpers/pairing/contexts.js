// `test` for a spec that opens sessions of its own: every browser context opened during a test, and
// every process handed to `hold` (a desktop driver, a CLI console, a peer), is closed as the test ends —
// passed, failed or timed out — so no page, peer connection or child process outlives it in the worker.
import { test as base, expect } from '@playwright/test';

export const test = base.extend({
  ownContexts: [async ({ browser }, use) => {
    const before = new Set(browser.contexts());
    await use();
    await Promise.allSettled(browser.contexts().filter((c) => !before.has(c)).map((c) => c.close()));
  }, { auto: true }],
  // `hold(x)` gives back x, closed last-in first-out at the test's end; a body's own finally may not run on a timeout.
  hold: async ({}, use) => {
    const held = [];
    await use((x) => { if (x) held.push(x); return x; });
    for (const x of held.reverse()) await Promise.resolve().then(() => x.close()).catch(() => {});
  },
});

export { expect };
