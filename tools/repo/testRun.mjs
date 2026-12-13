// `node --test` sized to this machine: half its cores, at least 1 and at most 6, so a suite
// leaves the machine usable. STENCIL_TEST_CONCURRENCY overrides; other arguments pass through.
// A bare run holds its total to package.json `stencil.testFloor`, and each folder to `stencil.testFloors`
// ({ "tests/net": N }), counted through this module's default export run as a `--test-reporter`.
//   node ../tools/repo/testRun.mjs [node --test args...]   (run from a package folder)
import { spawn } from 'node:child_process';
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { availableParallelism, tmpdir } from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

export const MAX_WORKERS = 6;

export const testWorkers = (cores = availableParallelism(), override = process.env.STENCIL_TEST_CONCURRENCY) => {
  const asked = Number.parseInt(override ?? '', 10);
  if (Number.isInteger(asked) && asked > 0) return asked;
  return Math.max(1, Math.min(MAX_WORKERS, Math.floor(cores / 2)));
};

// The floor a bare run in `dir` answers to, or null: a filtered or file-scoped run counts a fraction.
export const floorFor = (dir, args) => {
  const manifest = path.join(dir, 'package.json');
  if (args.length || !existsSync(manifest)) return null;
  const floor = JSON.parse(readFileSync(manifest, 'utf8')).stencil?.testFloor;
  return Number.isInteger(floor) && floor > 0 ? floor : null;
};

export const isCounted = (ev) => (ev.type === 'test:pass' || ev.type === 'test:fail')
  && ev.data.details?.type !== 'suite' && typeof ev.data.file === 'string';

export default async function* testFiles(source) {
  for await (const ev of source) {
    if (isCounted(ev)) yield `${path.relative(process.cwd(), ev.data.file).split(path.sep).join('/')}\n`;
  }
}

// The per-folder floors a bare run in `dir` answers to, or null when it names none.
export const folderFloorsFor = (dir, args) => {
  const manifest = path.join(dir, 'package.json');
  if (args.length || !existsSync(manifest)) return null;
  const floors = JSON.parse(readFileSync(manifest, 'utf8')).stencil?.testFloors;
  if (!floors || typeof floors !== 'object') return null;
  const valid = Object.entries(floors).filter(([dir, n]) => dir && Number.isInteger(n) && n > 0);
  return valid.length ? Object.fromEntries(valid) : null;
};

// One message per folder whose tests (one file path per test, as testFiles writes) fall under its floor.
// `tests/*` counts only the files directly in tests/, so the root's lints keep a floor of their own.
export const folderVerdicts = (name, files, floors) => Object.entries(floors).flatMap(([dir, floor]) => {
  const direct = dir.endsWith('/*');
  const prefix = `${dir.replace(/\/\*$/, '').replace(/\/+$/, '')}/`;
  const count = files.filter((f) => f.startsWith(prefix) && !(direct && f.slice(prefix.length).includes('/'))).length;
  return count < floor ? [`${name} ${dir} collapsed to ${count} tests, floor is ${floor}`] : [];
});

// The `# tests N` total of a TAP report, or null when the run printed none.
export const tapTotal = (tap) => {
  const m = /^# tests (\d+)$/m.exec(tap);
  return m ? Number(m[1]) : null;
};

export const floorVerdict = (name, total, floor) => {
  if (total === null) return `${name}: the runner printed no test total`;
  return total < floor ? `${name} suite collapsed to ${total} tests, floor is ${floor}` : null;
};

if (import.meta.url === pathToFileURL(process.argv[1] || '').href) {
  const args = process.argv.slice(2);
  const floor = floorFor(process.cwd(), args);
  const folders = folderFloorsFor(process.cwd(), args);
  const scratch = floor === null && folders === null ? null : mkdtempSync(path.join(tmpdir(), 'stencil-tap-'));
  const tapFile = floor === null ? null : path.join(scratch, 'report.tap');
  const filesFile = folders === null ? null : path.join(scratch, 'files.txt');
  const reporters = scratch ? ['--test-reporter=spec', '--test-reporter-destination=stdout'] : [];
  if (tapFile) reporters.push('--test-reporter=tap', `--test-reporter-destination=${tapFile}`);
  if (filesFile) {
    // As a file: URL — a Windows drive path is no module specifier.
    reporters.push(`--test-reporter=${import.meta.url}`,
      `--test-reporter-destination=${filesFile}`);
  }
  const child = spawn(process.execPath,
    ['--test', `--test-concurrency=${testWorkers()}`, ...reporters, ...args], { stdio: 'inherit' });
  // Ctrl-C reaches the child through the terminal; the runner only waits for it and mirrors its end.
  for (const sig of ['SIGINT', 'SIGTERM']) process.on(sig, () => child.kill(sig));
  child.on('error', (err) => { console.error(err.message); process.exit(1); });
  child.on('exit', (code, signal) => {
    let status = code ?? (signal ? 1 : 0);
    const name = path.basename(process.cwd());
    const problems = [];
    if (tapFile) {
      const tap = existsSync(tapFile) ? readFileSync(tapFile, 'utf8') : '';
      problems.push(floorVerdict(name, tapTotal(tap), floor));
    }
    if (filesFile) {
      const files = existsSync(filesFile) ? readFileSync(filesFile, 'utf8').split('\n').filter(Boolean) : [];
      problems.push(...folderVerdicts(name, files, folders));
    }
    for (const problem of problems.filter(Boolean)) {
      if (!signal) { console.error(`test-count floor: ${problem}`); status = 1; }
    }
    if (scratch) rmSync(scratch, { recursive: true, force: true });
    process.exit(status);
  });
}
