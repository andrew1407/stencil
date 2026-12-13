// Browser tabs in a pairing (contracts/pair §8): two tabs booted side by side, a host letting a guest
// in by invite and answer codes, a code's SDP read back through the app's own decoder, and what the
// pair specs read and set on a tab — its canvas's centre pixel and a custom select's pick.
import { expect } from '@playwright/test';
import { gotoApp } from '../boot.js';

// A host and a guest tab, each booted in a browser context of its own (`context` its options).
export const twoTabs = async (browser, { context = {}, motion = '' } = {}) => ({
  host: await gotoApp(await (await browser.newContext(context)).newPage(), { motion }),
  guest: await gotoApp(await (await browser.newContext(context)).newPage(), { motion }),
});

// Resolves once the guest has joined; `access` is the invite's (§6b).
export const pairTabs = async (host, guest, { access = 'edit', timeout = 20_000 } = {}) => {
  const offer = await host.evaluate((a) => window.stencil.pair.invite(a), access);
  const answer = await guest.evaluate((c) => window.stencil.pair.join(c), offer);
  const accepted = await host.evaluate((c) => window.stencil.pair.accept(c), answer);
  await expect.poll(() => guest.evaluate(() => window.stencil.pair.status), { timeout }).toBe('joined');
  return { offer, answer, accepted };
};

export const sdpOf = (page, code) => page.evaluate(async (c) => {
  const { decodeCode } = await import('/js/net/pair/rtc/codes.js');
  try { return (await decodeCode('offer', c)).sdp; } catch { return (await decodeCode('answer', c)).sdp; }
}, code);

// "r,g,b", or null while the editor shows no picture.
export const centre = (page) => page.evaluate(() => {
  const c = document.querySelector('canvas#canvas') || document.querySelector('canvas');
  if (!window.stencil.imageSize?.width) return null;
  return [...c.getContext('2d').getImageData(c.width / 2 | 0, c.height / 2 | 0, 1, 1).data].slice(0, 3).join(',');
});

// The custom select stands over a real <select>: a pick is its value and the change event it fires.
export const pick = (page, selector, value) => page.evaluate(([sel, v]) => {
  const el = document.querySelector(sel);
  el.value = v;
  el.dispatchEvent(new Event('change', { bubbles: true }));
}, [selector, value]);

// Every place a tab keeps things — localStorage and each IndexedDB store — that mentions a pair
// address (`<linkId>.pair.invalid`, contracts/pair §7), as `where: excerpt`; [] when none does.
export const storedPairAddresses = (page) => page.evaluate(async () => {
  const hits = [];
  const look = (where, value) => {
    const text = typeof value === 'string' ? value : JSON.stringify(value) ?? '';
    const at = text.indexOf('.pair.invalid');
    if (at >= 0) hits.push(`${where}: ${text.slice(Math.max(0, at - 40), at + 13)}`);
  };
  for (let i = 0; i < localStorage.length; i++) look(`localStorage ${localStorage.key(i)}`, localStorage.getItem(localStorage.key(i)));
  for (const { name } of await indexedDB.databases()) {
    const db = await new Promise((ok, fail) => { const r = indexedDB.open(name); r.onsuccess = () => ok(r.result); r.onerror = () => fail(r.error); });
    for (const store of db.objectStoreNames) {
      const all = await new Promise((ok, fail) => {
        const r = db.transaction(store).objectStore(store).getAll();
        r.onsuccess = () => ok(r.result); r.onerror = () => fail(r.error);
      });
      look(`indexedDB ${name}/${store}`, all);
    }
    db.close();
  }
  return hits;
});
