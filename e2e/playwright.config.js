// Stencil E2E — one Node/Playwright harness for every surface: browser-app, browser-extension,
// fullstack (browser app + real Go server), server-protocol (black-box REST/WS/TCP), pairing and cli.
// `webServer` serves browser/ + common/ + the e2e fixtures (the app at APP_URL, 127.0.0.1:8188/);
// `globalSetup` brings up db+redis+server only when E2E_STACK=1, and the stack-dependent
// projects self-skip otherwise (helpers/server/api.js `stackEnabled`).
import { defineConfig, devices } from '@playwright/test';
import { APP_URL } from './helpers/config.js';

export default defineConfig({
  testDir: './tests',
  fullyParallel: false,        // per-project: the UI projects opt in, the stack ones stay serial
  // A STACK run stays single-file: `fullstack` and `server-protocol` share one server and one
  // fixed LLM-stub port, so they must never overlap.
  workers: process.env.E2E_STACK === '1' ? 1 : 8,
  forbidOnly: !!process.env.CI,
  retries: 0,                  // a flaky spec fails CI rather than passing as "flaky"
  reporter: [['list'], ['html', { open: 'never' }]],
  timeout: 60_000,
  globalSetup: './helpers/compose/setup.js',
  globalTeardown: './helpers/compose/teardown.js',

  use: {
    baseURL: APP_URL,
    trace: 'retain-on-failure',
    serviceWorkers: 'block',   // keep browser/sw.js from caching state across tests
  },

  webServer: {
    command: 'node helpers/static-server.js',
    // A dedicated port on 127.0.0.1 (see helpers/config.js); a busy port fails the run rather
    // than serving another checkout's tree. `url` pins the readiness probe to that host.
    url: APP_URL,
    reuseExistingServer: false,
    stdout: 'ignore',
    stderr: 'pipe',
  },

  projects: [
    {
      name: 'browser-app',
      testMatch: /tests\/browser\/.*\.spec\.js$/,
      fullyParallel: true,
      workers: 4,
      use: { ...devices['Desktop Chrome'] },
    },
    {
      // Persistent context + unpacked extension is created inside the test (Playwright's
      // default `page` fixture can't load extensions), so no `use.channel` here.
      name: 'browser-extension',
      testMatch: /tests\/browser-extension\/.*\.spec\.js$/,
      fullyParallel: true,
      workers: 4,
    },
    {
      name: 'fullstack',
      testMatch: /tests\/fullstack\/.*\.spec\.js$/,
      workers: 1,
      use: { ...devices['Desktop Chrome'] },
    },
    {
      name: 'server-protocol',
      testMatch: /tests\/server\/.*\.spec\.js$/,
      workers: 1,
    },
    {
      // Direct pairing across the apps: browser tabs, desktop windows through their driver and CLI
      // consoles; self-skips without the CLI or the desktop driver, fails under E2E_REQUIRE_PAIRING=1.
      name: 'pairing',
      testMatch: /tests\/pairing\/.*\.spec\.js$/,
      workers: 1,
      use: { ...devices['Desktop Chrome'] },
    },
    {
      // Black-box the Zig CLI binary (no browser, no stack). Self-skips if the binary
      // isn't built; the URL-input case uses the shared static server on :8188.
      name: 'cli',
      testMatch: /tests\/cli\/.*\.spec\.js$/,
      fullyParallel: true,
      workers: 4,
    },
  ],
});
