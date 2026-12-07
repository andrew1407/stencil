// check.mjs: the live THIRD_PARTY_NOTICES.md names every package the server, mcp and bot
// lockfiles pull in, and a row taken out of it is reported against the lockfile that needs it.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { cargoCrates, goModules, listed, NOTICES, nugetPackages, run, section } from './check.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');

const withNotices = (edit, check) => {
  const dir = mkdtempSync(path.join(tmpdir(), 'notices-'));
  try {
    for (const rel of [NOTICES, 'server/go.mod', 'mcp/Cargo.lock', 'bot/src']) {
      cpSync(path.join(ROOT, rel), path.join(dir, rel), { recursive: true });
    }
    const file = path.join(dir, NOTICES);
    writeFileSync(file, edit(readFileSync(file, 'utf8')));
    check(run(dir).problems);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
};

test('the live tree: every shipped package is listed under its artifact', () => {
  assert.deepEqual(run().problems, []);
});

test('the lockfile parsers read direct and indirect packages, never the crate or a project', () => {
  const mod = 'module x\n\nrequire github.com/a/b/v5 v5.1.0\n\nrequire (\n\tgolang.org/x/text v0.29.0 // indirect\n)\n';
  assert.deepEqual(goModules(mod), ['github.com/a/b/v5', 'golang.org/x/text']);
  const lock = '[[package]]\nname = "serde"\nversion = "1"\nsource = "registry+x"\n\n[[package]]\nname = "stencil-mcp"\nversion = "1"\n';
  assert.deepEqual(cargoCrates(lock), ['serde']);
  const nuget = { dependencies: { 'net11.0': { 'A.B': { type: 'Direct' }, 'a.c': { type: 'Project' } } } };
  assert.deepEqual(nugetPackages(JSON.stringify(nuget)), ['A.B']);
});

test('a name matches whole, by a Go module\'s last segment, or under a dotted prefix row', () => {
  const text = '| [github.com/x/pgx/v5](u), [puddle](u) | MIT |\n| schemars_derive | MIT |\n| Microsoft.Extensions Logging, Logging.Console | MIT |\n';
  assert.ok(listed('github.com/x/pgx/v5', text));
  assert.ok(listed('github.com/x/puddle/v2', text));
  assert.ok(listed('Microsoft.Extensions.Logging.Console', text));
  assert.ok(!listed('schemars', text), 'a longer crate name does not list its prefix');
  assert.ok(!listed('Microsoft.Extensions.Hosting', text));
});

test('a row taken out is reported for the server, mcp and bot lockfiles alike', () => {
  withNotices((t) => t.replace(/^\| \[github\.com\/coder\/websocket\].*\n/m, ''), (problems) => {
    assert.deepEqual(problems, ['server/go.mod: github.com/coder/websocket is not listed under "## server"']);
  });
  withNotices((t) => t.replace('| schemars, dyn-clone, ref-cast |', '| dyn-clone, ref-cast |'), (problems) => {
    assert.deepEqual(problems, ['mcp/Cargo.lock: schemars is not listed under "## mcp"']);
  });
  withNotices((t) => t.replace(' Logging.Console,', ''), (problems) => {
    assert.deepEqual(problems, ['bot/src/Stencil.TelegramBot.Bot/packages.lock.json: Microsoft.Extensions.Logging.Console is not listed under "## bot"']);
  });
});

test('a missing section is named, and a package listed only under another artifact does not count', () => {
  withNotices((t) => t.replace('## bot', '## robot'), (problems) => {
    assert.deepEqual(problems, [`${NOTICES}: no "## bot" section`]);
  });
  const live = readFileSync(path.join(ROOT, NOTICES), 'utf8');
  assert.ok(!listed('tokio', section(live, 'server')));
});
