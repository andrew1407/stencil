// A live `stencil --console` on a pipe kept open, so lines go in one at a time as a pairing needs them:
// `until` waits for what the console prints (nudging it with a status line, since it acts on the pairing
// at each prompt), `mark` starts a fresh read, `lines` reads the working layout's count back, and
// `close` resolves once the process is gone.
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { CLI_BIN } from './run.js';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

export const openConsole = (cwd, { env = {} } = {}) => {
  const child = spawn(CLI_BIN, ['--console'], { cwd, env: { ...process.env, ...env } });
  let gone = null;   // why the console is no longer there, once it is not
  const exited = new Promise((resolve) => {
    child.once('error', (e) => { gone ??= e.message; resolve(); });
    child.once('close', (code, signal) => { gone ??= `exited ${signal ?? code}`; resolve(); });
  });
  child.stdin.on('error', () => {});   // a line written as the console goes: `gone` says it
  const c = { out: '', pid: child.pid, send: (line) => { if (!gone && child.stdin.writable) child.stdin.write(`${line}\n`); } };
  child.stdout.on('data', (d) => { c.out += d; });
  child.stderr.on('data', (d) => { c.out += d; });
  // `/exit`, then SIGKILL after `grace` ms; resolves on the child's exit, so nothing outlives a test.
  c.close = async (grace = 2000) => {
    if (!gone && child.stdin.writable) child.stdin.end('/exit\n');
    const timer = setTimeout(() => child.kill('SIGKILL'), grace);
    try { await exited; } finally { clearTimeout(timer); }
  };
  // Where the next read starts: what was printed before it is never matched again.
  c.mark = () => c.out.length;
  c.until = async (re, { timeout = 30_000, nudge = true, from = 0 } = {}) => {
    const t0 = Date.now();
    while (Date.now() - t0 < timeout) {
      const m = re.exec(c.out.slice(from));
      if (m) return m;
      if (gone) throw new Error(`console ${gone} before it printed ${re}:\n${c.out.slice(-2000)}`);
      if (nudge) c.send('/pair status');
      await sleep(nudge ? 400 : 50);
    }
    throw new Error(`console never printed ${re}:\n${c.out.slice(-2000)}`);
  };
  // How many lines the console's working layout holds, read back through `/layout <file>`; polls
  // until `want` when given.
  c.lines = async (dir, want = null) => {
    const file = path.join(dir, 'layout.json');
    let n = -1;
    for (let i = 0; i < 60 && !gone; i++) {
      c.send(`/layout ${file}`);
      await sleep(300);
      try { n = JSON.parse(readFileSync(file, 'utf8')).lines.length; } catch { continue; }
      if (want == null || n === want) return n;
    }
    return n;
  };
  return c;
};
