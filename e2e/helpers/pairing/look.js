// What a peer of helpers/pairing/peers.js shows beyond its line count: each line's colour and the picture's
// filter, read back from a browser tab's facade, a desktop window's driver `state` and a console's
// `/layout` export; `script` runs one `.stc` text, statements split by ';', as each app's user would type it.
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

const browserLook = ({ page }) => ({
  script: (text) => page.evaluate((t) => window.stencil.execScript(t.replaceAll(';', '\n')), text),
  look: () => page.evaluate(() => ({
    colors: window.stencil.lines.map((l) => String(l.color).toLowerCase()), filter: window.stencil.settings.filter,
  })),
});

const desktopLook = ({ driver }) => ({
  script: (text) => driver.ask({ cmd: 'console', line: `script ${text}` }),
  look: async () => {
    const { colors, filter } = await driver.ask({ cmd: 'state' });
    return { colors, filter };
  },
});

// A console's layout file is read once it is written; the folder goes with the read.
const cliLook = ({ console: c }) => ({
  script: async (text) => { c.send(`/script ${text}`); },
  look: async () => {
    const dir = mkdtempSync(path.join(os.tmpdir(), 'stencil_look_'));
    const file = path.join(dir, 'layout.json');
    try {
      c.send(`/layout ${file}`);
      for (let i = 0; i < 40; i++) {
        await sleep(150);
        try {
          const l = JSON.parse(readFileSync(file, 'utf8'));
          return { colors: l.lines.map((x) => String(x.color).toLowerCase()), filter: l.imageFilter ?? 'none' };
        } catch { /* not written yet */ }
      }
      return { colors: [], filter: null };
    } finally { rmSync(dir, { recursive: true, force: true }); }
  },
});

const LOOK = { browser: browserLook, desktop: desktopLook, cli: cliLook };
export const lookOf = (peer) => LOOK[peer.kind](peer);
