// The desktop side of the cross-app pairing e2e: desktop/build/stencil_pair_driver, one offscreen
// window per process with a state folder of its own, driven by JSON lines and answering each with one
// (desktop/tests/driver/pairDriver.cpp). Build it with `cmake --build desktop/build --target stencil_pair_driver`.
import { spawn } from 'node:child_process';
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const DESKTOP_DRIVER = process.env.STENCIL_DESKTOP_DRIVER
  || path.resolve(HERE, '../../../desktop/build/stencil_pair_driver');
export const desktopAvailable = () => existsSync(DESKTOP_DRIVER);

// Resolves once the window is up; `ask(cmd)` sends one command and resolves to its answer, and
// `close()` resolves once the process is gone and its state folder with it. `bin`, `args` and `tmp`
// stand another program in for the driver, and put its state folder elsewhere (tests/pairing/teardown.spec.js).
export const openDesktop = async ({ timeout = 30_000, bin = DESKTOP_DRIVER, args = [], tmp = os.tmpdir() } = {}) => {
  const state = mkdtempSync(path.join(tmp, 'stencil_driver_'));
  const child = spawn(bin, args, {
    env: { ...process.env, QT_QPA_PLATFORM: 'offscreen', STENCIL_NO_ANIM: '1', STENCIL_STATE_DIR: state },
  });
  const waiting = [];
  let buf = '', log = '', broken = null;
  // An answer names no command and is matched by order alone, so one that never came leaves every
  // later one a caller behind: the first miss fails every waiter and every later ask.
  const fail = (why) => {
    broken ??= new Error(`desktop driver (pid ${child.pid}): ${why}\n${log}`);
    for (const w of waiting.splice(0)) w.reject(broken);
  };
  const exited = new Promise((resolve) => {
    child.once('error', (e) => { fail(e.message); resolve(); });
    child.once('close', (code, signal) => { fail(`exited ${signal ?? code}`); resolve(); });
  });
  child.stdin.on('error', () => {});   // a command written as the driver goes: `broken` says it
  child.stdout.on('data', (d) => {
    buf += d;
    for (let i; (i = buf.indexOf('\n')) >= 0;) {
      const line = buf.slice(0, i);
      buf = buf.slice(i + 1);
      let answer;
      try { answer = JSON.parse(line); } catch { log = `${log}${line}\n`.slice(-4000); continue; }
      waiting.shift()?.resolve(answer);
    }
  });
  child.stderr.on('data', (d) => { log = (log + d).slice(-4000); });
  const next = (what) => new Promise((resolve, reject) => {
    if (broken) return reject(broken);
    const timer = setTimeout(() => fail(`no answer to ${what} in ${timeout} ms`), timeout);
    waiting.push({
      resolve: (v) => { clearTimeout(timer); resolve(v); },
      reject: (e) => { clearTimeout(timer); reject(e); },
    });
  });
  // `quit`, then SIGKILL after `grace` ms.
  const close = async (grace = 2000) => {
    if (child.stdin.writable) child.stdin.end(`${JSON.stringify({ cmd: 'quit' })}\n`);
    const timer = setTimeout(() => child.kill('SIGKILL'), grace);
    try { await exited; } finally { clearTimeout(timer); rmSync(state, { recursive: true, force: true }); }
  };
  try { await next('start'); } catch (err) { await close(0); throw err; }
  const ask = async (cmd) => {
    const answer = next(cmd.cmd);
    if (!broken) child.stdin.write(`${JSON.stringify(cmd)}\n`);
    const r = await answer;
    if (!r.ok) throw new Error(`desktop driver ${cmd.cmd}: ${r.error}`);
    return r;
  };
  return { ask, close, pid: child.pid };
};
