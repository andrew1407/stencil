// What every cross-app pairing spec starts from: the gate on the built apps, the poll a sync is given,
// and one host letting its guests in by invite and answer codes (contracts/pair §8).
import { expect } from '@playwright/test';
import { cliAvailable } from '../cli/run.js';
import { desktopAvailable } from '../desktop/driver.js';

export const SYNC = { timeout: 30_000, intervals: [250, 500, 1000] };

// A spec without its apps is a reported skip; E2E_REQUIRE_PAIRING=1 (CI) fails it instead, so the
// cross-app coverage cannot fall away unseen.
export const needsApps = (test, { desktop = true } = {}) => {
  const missing = [
    !cliAvailable() && 'the CLI — (cd cli && zig build) or set STENCIL_CLI',
    desktop && !desktopAvailable() && 'the desktop driver — cmake --build desktop/build --target stencil_pair_driver, or set STENCIL_DESKTOP_DRIVER',
  ].filter(Boolean).join('; ');
  if (!missing) return;
  if (!process.env.E2E_REQUIRE_PAIRING) return test.skip(true, `build ${missing}`);
  test.beforeEach(() => { throw new Error(`E2E_REQUIRE_PAIRING is set and a pairing app is not built: ${missing}`); });
};

// `access` is what each guest may do once let in (§6b).
export const pairAll = async (host, guests, access = 'edit') => {
  await host.blank();
  await host.host();
  for (const g of guests) {
    const invite = await host.invite(access);
    await invite.accept(await g.join(invite.code));
    await expect.poll(() => g.joined(), { ...SYNC, message: `${g.name} joins ${host.name}` }).toBe(true);
  }
};
