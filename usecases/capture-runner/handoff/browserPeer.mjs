// The browser on the far side of the terminal pairing scenes (config/cli.json `peer`), one act per scene in
// order, trading codes with the console through handoff/values.py's files under names of the act's own:
// `viewer` invites a viewer; `guest` joins the console's invite and asks its shared assistant chat once told
// to, the picture attached to its question; the filmed acts are filmedPeer.mjs's. It stays paired until `stop`.
import fs from 'node:fs';
import { e2e } from '../lib/playwright.mjs';
import { given, taken } from './codes.mjs';
import { FILMED_ACTS, keepCasts } from './filmedPeer.mjs';

const { gotoApp } = await e2e('helpers/boot.js');

// The scenes before an act's first word outlast an invite's TTL, so each invite waits for it.
const IDLE_MS = 60 * 60_000;

const ACTS = {
  async viewer({ page, dir, timeoutMs }) {
    await taken(dir, 'viewerReady', IDLE_MS);
    given(dir, 'viewerOffer', await page.evaluate(() => window.stencil.pair.invite('view')));
    await page.evaluate((code) => window.stencil.pair.accept(code), await taken(dir, 'viewerAnswer', timeoutMs));
  },
  async guest({ browser, dir, look, timeoutMs, opened }) {
    const guest = await (await browser.newContext()).newPage();
    opened.push(guest);
    guest.on('dialog', (d) => d.accept());
    await gotoApp(guest);
    const offer = await taken(dir, 'chatInvite', IDLE_MS);
    given(dir, 'chatAnswer', await guest.evaluate((code) => window.stencil.pair.join(code), offer));
    await guest.waitForFunction(() => window.stencil.pair.status === 'joined', null, { timeout: timeoutMs });
    await guest.locator('#chat-btn').click();
    await taken(dir, 'chatGo', timeoutMs);   // asked once the console films, so the clip catches it
    // The shared chat carries pictures (contracts/pair §6c): the question goes with the cat attached.
    await guest.locator('#chat-attach-input').setInputFiles(look.picture);
    await guest.locator('#chat-attachments .chat-attach-chip').first().waitFor({ timeout: timeoutMs });
    await guest.locator('#chat-input').fill(look.ask);
    await guest.locator('#chat-input').press('Enter');
    given(dir, 'chatSent', '1');
  },
};

// `look` is config/cli.json's sessions.peer — the name shared, the line drawn, the guest's question — with
// `picture`, the file the host shares (cliTerminal.mjs hands it the rendered cat).
export async function startBrowserPeer({ browser, dir, look, acts, timeoutMs = 90_000 }) {
  fs.rmSync(dir, { recursive: true, force: true });
  fs.mkdirSync(dir, { recursive: true });
  const page = await browser.newPage();
  const opened = [page];
  const casts = [];   // the filmed acts' screencasts (filmedPeer.mjs)
  const run = (async () => {
    await gotoApp(page);
    const picture = `data:image/png;base64,${fs.readFileSync(look.picture).toString('base64')}`;
    await page.evaluate(async ([url, name]) => {
      await window.stencil.load(url, { name });
      await window.stencil.pair.host();
    }, [picture, look.name]);
    for (const act of acts) await (ACTS[act] ?? FILMED_ACTS[act])({ browser, page, dir, look, timeoutMs, opened, casts });
  })();
  const stop = async () => {
    await keepCasts(casts).catch((e) => console.warn(`  pairing peer cast: ${e.message}`));
    for (const { page: p } of casts) await p.context().close().catch(() => {});
    for (const p of opened) {
      await p.evaluate(() => window.stencil.pair.leave()).catch(() => {});
      await p.close().catch(() => {});
    }
  };
  return { done: run, stop };
}
