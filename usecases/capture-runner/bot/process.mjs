// The bot run for one capture (bot.mjs --start-bot): `dotnet run` in bot/, stopped when the capture
// ends, with a data directory of its own that is deleted then. The bot reads its own bot/.env, so this file never reads or passes its token. A copy
// already running on this machine refuses the start, since two copies polling one token knock
// each other off; a copy running elsewhere cannot be seen from here.
import { execFileSync, spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { repoPath, scratchDir } from '../lib/paths.mjs';

const PROJECT = 'src/Stencil.TelegramBot.Bot';
const READY = /@\S+ started/;

const runningHere = () => {
  try { return execFileSync('pgrep', ['-x', 'Stencil.TelegramBot.Bot'], { encoding: 'utf8' }).trim() !== ''; }
  catch { return false; }
};

// `env` is laid over this process's environment, and a real variable beats bot/.env (the stub
// model's STENCIL_LLM_* below). Resolves once the bot logs that it is polling; `stop()` ends it. Its output goes to
// .out/bot-process/bot.log, the first place to look when a reply never comes.
export async function startBot({ readyMs = 300_000, env = {} } = {}) {
  if (runningHere()) throw new Error('a Stencil bot is already running on this machine: stop it or drop --start-bot');
  const dir = scratchDir('bot-process');
  const log = path.join(dir, 'bot.log');
  // The bot's per-user data (sessions, pictures) lives here for this run only, then goes with stop().
  const data = path.join(dir, 'data');
  const sink = fs.createWriteStream(log);
  const child = spawn('dotnet', ['run', '--project', PROJECT], { cwd: repoPath('bot'), env: { ...process.env, STENCIL_BOT_DATA_DIR: data, ...env }, stdio: ['ignore', 'pipe', 'pipe'], detached: true });
  const stop = () => new Promise((done) => {
    const gone = () => { fs.rmSync(data, { recursive: true, force: true }); done(); };
    if (child.exitCode !== null) { gone(); return; }
    child.once('exit', gone);
    // `dotnet run` starts the bot as a child of its own: the signal goes to the whole group.
    const signal = (sig) => { try { process.kill(-child.pid, sig); } catch { /* already gone */ } };
    signal('SIGINT');
    setTimeout(() => signal('SIGKILL'), 10_000).unref();
  });
  await new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error(`the bot did not start within ${readyMs / 1000} s (see ${log})`)), readyMs);
    const watch = (chunk) => {
      sink.write(chunk);
      if (READY.test(String(chunk))) { clearTimeout(timer); resolve(); }
    };
    child.stdout.on('data', watch);
    child.stderr.on('data', watch);
    child.once('exit', (code) => { clearTimeout(timer); reject(new Error(`the bot exited with ${code} before it started (see ${log})`)); });
  }).catch(async (err) => { await stop(); throw err; });
  // A capture that throws never reaches its own stop(): the bot goes down with this process anyway.
  const kill = () => { try { process.kill(-child.pid, 'SIGKILL'); } catch { /* already gone */ } };
  process.once('exit', kill);
  console.log(`bot started (log ${log})`);
  return { stop };
}
