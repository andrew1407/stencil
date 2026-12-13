// One face over the three apps a pairing joins (contracts/pair): a browser tab through window.stencil,
// a desktop window through its driver (helpers/desktop/driver.js) and a CLI console (helpers/cli/session.js).
// Each peer hosts, invites and accepts, or joins; counts its lines, draws one, and counts the host's
// projects it lists; a host sets a guest's access by joining order (§6b), removes a guest (§5) and removes
// its project (a CLI host, which removes none, leaves instead); a guest says why its pairing ended.
// The desktop's driver speaks the same, its reason the close code itself. Each peer holds its page, driver
// or console too, for a helper that speaks more of its app (helpers/pairing/chat.js).
import { expect } from '@playwright/test';
import { gotoApp } from '../boot.js';
import { openDesktop } from '../desktop/driver.js';
import { openConsole } from '../cli/session.js';
import { mkdirSync } from 'node:fs';

// Why a guest's pairing ended, in the words the browser's window and the console both say.
const ENDED = { removed: 'the host removed you', badSecret: 'the invite did not match' };

const browserPeer = async (browser, name) => {
  const context = await browser.newContext();
  let page;
  try { page = await gotoApp(await context.newPage()); } catch (err) { await context.close(); throw err; }
  page.on('dialog', (d) => d.accept());
  const js = (fn, arg) => page.evaluate(fn, arg);
  const line = (y) => ({ lines: [{ points: [{ x: 20, y }, { x: 120, y }], color: '#ff0000' }] });
  return {
    kind: 'browser', name, page,
    blank: () => js(() => window.stencil.blank('#ff0000', { size: { width: 400, height: 300 } })),
    host: () => js(() => window.stencil.pair.host()),
    invite: async (access = 'edit') => {
      const code = await js((a) => window.stencil.pair.invite(a), access);
      return { code, accept: (answer) => js((a) => window.stencil.pair.accept(a), answer) };
    },
    join: (code) => js((c) => window.stencil.pair.join(c), code),
    joined: async () => (await js(() => window.stencil.pair.status)) === 'joined',
    lines: () => js(() => window.stencil.lines.length),
    draw: (y) => js((l) => window.stencil.applyLayout(l, { mode: 'combine' }), line(y)),
    // A viewer's line, and new work it names for the host (§6a), are refused by its own facade, by name.
    drawRefused: async (y) => {
      const drew = await js((l) => {
        try { window.stencil.applyLayout(l, { mode: 'combine' }); return ''; } catch (e) { return String(e?.message || e); }
      }, line(y));
      expect(drew, `${name}'s facade refuses a viewer's line`).toMatch(/View only/);
      const made = await js(async () => {
        try { await window.stencil.blank('#00ff00', { size: { width: 60, height: 40 }, address: window.stencil.pair.address }); return ''; }
        catch (e) { return String(e?.message || e); }
      });
      expect(made, `${name}'s facade refuses new work for the host`).toMatch(/View only/);
    },
    listed: () => js(async () => (await window.stencil.serverProjects()).length),
    remove: () => js(() => window.stencil.current.remove()),
    setAccess: (n, level) => js(([i, a]) => window.stencil.pair.setAccess(window.stencil.pair.peers[i - 1].id, a), [n, level]),
    access: () => js(() => window.stencil.pair.access),
    guests: () => js(() => window.stencil.pair.peers.length),
    removeGuest: (n) => js((i) => window.stencil.pair.remove(window.stencil.pair.peers[i - 1].id), n),
    // Ended — for `why` when one is named: another reason is an error there and then, not a wait.
    ended: async (why) => {
      const said = await js(() => (window.stencil.pair.status === 'ended' ? document.getElementById('pair-status')?.textContent ?? '' : null));
      if (said !== null && why && said !== `Pairing ended — ${ENDED[why]}`) throw new Error(`${name} says "${said}", not "${ENDED[why]}"`);
      return said !== null;
    },
    close: () => context.close(),
  };
};

const desktopPeer = async (name) => {
  const d = await openDesktop();
  return {
    kind: 'desktop', name, driver: d,
    blank: () => d.ask({ cmd: 'blank', color: '#ff0000', w: 400, h: 300 }),
    host: () => d.ask({ cmd: 'host' }),
    invite: async (access = 'edit') => {
      const { invite, code } = await d.ask({ cmd: 'invite', access });
      return { code, accept: (answer) => d.ask({ cmd: 'accept', invite, code: answer }) };
    },
    join: async (code) => (await d.ask({ cmd: 'join', code })).code,
    joined: async () => (await d.ask({ cmd: 'state' })).status === 'joined',
    lines: async () => (await d.ask({ cmd: 'state' })).lines,
    draw: (y) => d.ask({ cmd: 'draw', y }),
    // A viewer's window refuses the edit itself, through the console's script as a user types it (§6b).
    drawRefused: async (y) => {
      const { said } = await d.ask({ cmd: 'console', line: `script @line (20, ${y}) (120, ${y})` });
      expect(said.join('\n'), `${name}'s window refuses a viewer's line`).toMatch(/View only/);
    },
    listed: async () => (await d.ask({ cmd: 'projects' })).ids.length,
    remove: () => d.ask({ cmd: 'remove' }),
    setAccess: (n, level) => d.ask({ cmd: 'access', n, access: level }),
    access: async () => (await d.ask({ cmd: 'state' })).access,
    guests: async () => (await d.ask({ cmd: 'state' })).peers,
    removeGuest: (n) => d.ask({ cmd: 'kick', n }),
    // Ended — for `why` when one is named, by the close code the window ended with.
    ended: async (why) => {
      const { status, endCode } = await d.ask({ cmd: 'state' });
      if (status !== 'ended') return false;
      if (why && endCode !== why) throw new Error(`${name} ended "${endCode}", not "${why}"`);
      return true;
    },
    close: () => d.close(),
  };
};

// A CLI console names a guest by its verification code: the nth row `/pair status` lists.
const cliCodeOf = async (c, n) => {
  const from = c.mark();
  c.send('/pair status');
  const rows = new RegExp(`hosting "[^\\n]*" · \\d+ guest\\(s\\)[^\\n]*\\n((?: {2}"[^\\n]*" {2}\\S+ {2}verification \\d+\\r?\\n){${n}})`);
  const [, listed] = await c.until(rows, { nudge: false, from });
  return [...listed.matchAll(/verification (\d+)/g)][n - 1][1];
};

const cliPeer = (dir, name, env) => {
  mkdirSync(dir, { recursive: true });
  const c = openConsole(dir, { env });
  let joinedAt = 0;   // where this console's own join starts in what it printed
  return {
    kind: 'cli', name, console: c,
    blank: async () => { c.send('/blank 400 300 white'); },
    host: async () => {},   // the first invite hosts the console's picture
    invite: async (access = 'edit') => {
      const from = c.mark();
      c.send(`/pair invite ${access}`);
      const [, code] = await c.until(/(STENCIL-OFFER-1:\S+)/, { nudge: false, from });
      return {
        code,
        accept: async (answer) => {
          const at = c.mark();
          c.send(`/pair accept ${answer}`);
          await c.until(/answered — verification \d{8}/, { nudge: false, from: at });
        },
      };
    },
    join: async (code) => {
      joinedAt = c.mark();
      c.send(`/pair join ${code}`);
      return (await c.until(/(STENCIL-ANSWER-1:\S+)/, { nudge: false, from: joinedAt }))[1];
    },
    joined: async () => {
      const from = c.mark();
      c.send('/pair status');
      try { await c.until(/joined "/, { nudge: false, from, timeout: 1500 }); return true; } catch { return false; }
    },
    lines: () => c.lines(dir),
    draw: async (y) => { c.send(`/script @line (20, ${y}) (120, ${y})`); },
    // A viewer's console refuses the edit itself, saying it joined as a viewer (contracts/pair §6b).
    drawRefused: async (y) => {
      const from = c.mark();
      c.send(`/script @line (20, ${y}) (120, ${y})`);
      await c.until(/joined [^\n]* as a viewer/, { nudge: false, from });
    },
    listed: async () => {
      const from = c.mark();
      c.send('/projects');
      const m = await c.until(/projects on \S+ \((\d+)\)|no server connections/i, { nudge: false, from });
      return m[1] ? Number(m[1]) : 0;
    },
    remove: async () => { c.send('/pair leave'); },
    setAccess: async (n, level) => {
      const code = await cliCodeOf(c, n);
      const from = c.mark();
      c.send(`/pair access ${code} ${level}`);
      await c.until(/\(verification \d+\) is now/, { nudge: false, from });
    },
    access: async () => {
      const from = c.mark();
      c.send('/pair status');
      const m = await c.until(/joined ".*" · (viewer|editor)/, { nudge: false, from });
      return m[1] === 'viewer' ? 'view' : 'edit';
    },
    guests: async () => {
      const from = c.mark();
      c.send('/pair status');
      return Number((await c.until(/hosting "[^\n]*" · (\d+) guest\(s\)/, { nudge: false, from }))[1]);
    },
    removeGuest: async (n) => {
      const code = await cliCodeOf(c, n);
      const from = c.mark();
      c.send(`/pair remove ${code}`);
      await c.until(/removed "/, { nudge: false, from });
    },
    // The console says a pairing's end at its next prompt, so each ask nudges it with a status line.
    ended: async (why) => {
      c.send('/pair status');
      const said = /pairing ended \(([^)\n]*)\)|couldn't join "[^\n]*" — ([^\n]*)/.exec(c.out.slice(joinedAt));
      if (said && why && (said[1] ?? said[2]) !== ENDED[why]) throw new Error(`${name} says "${said[1] ?? said[2]}", not "${ENDED[why]}"`);
      return !!said;
    },
    close: () => c.close(),
  };
};

const OPEN = {
  browser: (browser, name) => browserPeer(browser, name),
  desktop: (browser, name) => desktopPeer(name),
  cli: (browser, name, dir, env) => cliPeer(`${dir}/${name.replace(' ', '')}`, name, env),
};

export const closePeers = (peers) => Promise.allSettled(peers.map((p) => p.close()));

// Two of each unless `kinds` says otherwise: the browser tabs in contexts of their own, each desktop and
// console its own process. A peer that fails to open closes the ones already opened; `hold` (the test's
// fixture) takes each as it opens, so a test that times out mid-way closes them too. `env` goes to each
// console's process (an assistant at the harness's stub, helpers/pairing/chat.js).
const ALL = ['browser', 'browser', 'desktop', 'desktop', 'cli', 'cli'];
export const openPeers = async (browser, dir, kinds = ALL, hold = (p) => p, { env } = {}) => {
  const peers = [];
  try {
    for (const kind of kinds) {
      const name = `${kind} ${peers.filter((p) => p.kind === kind).length + 1}`;
      peers.push(hold(await OPEN[kind](browser, name, dir, env)));
    }
  } catch (err) {
    await closePeers(peers);
    throw err;
  }
  return peers;
};
