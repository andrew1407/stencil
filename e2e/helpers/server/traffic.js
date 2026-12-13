// What a page sends the collaboration server, seen from both ends: the page counts each fetch it starts
// (an init script, so call before the page navigates) and Playwright each request that ends. `settled`
// waits for every started request to have ended, after one matching `landed` ended too — the write a
// step is waiting on, instead of a sleep sized to it. Under Playwright's clock (`page.clock.install()`),
// `page.clock.runFor` first fires every debounce or echo timer due in the interval, so `settled` after
// it is the write that timer would have started, or proof that none did.
import { expect } from '@playwright/test';
import { SERVER_URL } from './api.js';

export const watchServer = async (page) => {
  await page.addInitScript((origin) => {
    const real = window.fetch;
    let started = 0;
    Object.defineProperty(window, '__e2eServerFetches', { get: () => started });
    window.fetch = function (input, init) {
      const url = typeof input === 'string' ? input : input instanceof URL ? input.href : input?.url ?? '';
      if (url.startsWith(origin)) started++;
      return real.call(this, input, init);
    };
  }, SERVER_URL);
  const ended = [];
  const end = (r) => { if (r.url().startsWith(SERVER_URL)) ended.push(`${r.method()} ${new URL(r.url()).pathname}`); };
  page.on('requestfinished', end);
  page.on('requestfailed', end);
  const landed = (re) => ended.some((line) => re.test(line));
  const quiet = async () => ended.length >= await page.evaluate(() => /** @type {any} */ (window).__e2eServerFetches);
  return {
    landed,
    settled: (re = null, message = 'the page\'s server writes land') =>
      expect.poll(async () => (!re || landed(re)) && quiet(), { timeout: 20_000, message }).toBe(true),
  };
};

// The request lines `landed` matches, for a project id.
export const originalUpload = (id) => new RegExp(`^POST /projects/${id}/files/original$`);
export const resultUpload = (id) => new RegExp(`^POST /projects/${id}/files/result$`);
