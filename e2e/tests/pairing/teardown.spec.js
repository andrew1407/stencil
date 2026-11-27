// The pairing helpers give back what they take (helpers/desktop/driver.js, helpers/cli/session.js,
// helpers/pairing/peers.js): a driver that never starts, one that stops answering and one that ignores
// `quit` each end with no process and no state folder left, and peers opened before one that fails are
// closed. A stand-in driver (fixtures/mute-driver.mjs) plays the cases the real one never offers.
import { test, expect } from '../../helpers/pairing/contexts.js';
import { readdirSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { openDesktop } from '../../helpers/desktop/driver.js';
import { openConsole } from '../../helpers/cli/session.js';
import { needsApps } from '../../helpers/pairing/setup.js';
import { openPeers } from '../../helpers/pairing/peers.js';

const STAND_IN = fileURLToPath(new URL('../../fixtures/mute-driver.mjs', import.meta.url));
const standIn = (tmp, flags = []) => openDesktop({ timeout: 400, bin: process.execPath, args: [STAND_IN, ...flags], tmp });
const alive = (pid) => { try { process.kill(pid, 0); return true; } catch { return false; } };
const stateFolders = (tmp) => readdirSync(tmp).filter((name) => name.startsWith('stencil_driver_'));

test('a driver that never says it is ready is killed and its state folder removed', async ({}, testInfo) => {
  const tmp = testInfo.outputPath();
  const err = await standIn(tmp, ['--silent', '--stubborn']).then(() => null, (e) => e);
  expect(err?.message).toMatch(/desktop driver \(pid \d+\): no answer to start/);
  expect(alive(Number(/pid (\d+)/.exec(err.message)[1]))).toBe(false);
  expect(stateFolders(tmp)).toEqual([]);
});

test('an answer that never came fails every later ask, rather than answering the wrong one', async ({}, testInfo) => {
  const tmp = testInfo.outputPath();
  const driver = await standIn(tmp);
  try {
    expect(await driver.ask({ cmd: 'state' })).toMatchObject({ echo: 'state' });
    await expect(driver.ask({ cmd: 'mute' })).rejects.toThrow(/no answer to mute/);
    await expect(driver.ask({ cmd: 'state' })).rejects.toThrow(/no answer to mute/);
  } finally {
    await driver.close();
  }
  expect(alive(driver.pid)).toBe(false);
  expect(stateFolders(tmp)).toEqual([]);
});

test('closing waits for the driver to go, kills one that ignores quit, and removes its state folder', async ({}, testInfo) => {
  const tmp = testInfo.outputPath();
  const driver = await standIn(tmp, ['--stubborn']);
  expect(stateFolders(tmp)).toHaveLength(1);
  await driver.close(200);
  expect(alive(driver.pid)).toBe(false);
  expect(stateFolders(tmp)).toEqual([]);
});

test.describe('the console', () => {
  needsApps(test, { desktop: false });
  test('closing a console waits for it to exit', async ({}, testInfo) => {
    const cli = openConsole(testInfo.outputPath());
    cli.send('/pair status');
    await cli.until(/not pairing/, { nudge: false });
    await cli.close();
    expect(alive(cli.pid)).toBe(false);
  });
});

test('peers opened before one that fails to open are closed', async ({ browser }, testInfo) => {
  const before = browser.contexts().length;
  await expect(openPeers(browser, testInfo.outputPath(), ['browser', 'browser', 'no such app'])).rejects.toThrow();
  expect(browser.contexts()).toHaveLength(before);
});
