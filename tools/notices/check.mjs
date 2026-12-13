// THIRD_PARTY_NOTICES.md names every package a shipped artifact pulls in: the server's go.mod, the mcp
// Cargo.lock, the bot's packages.lock.json files, the cli's build.zig.zon and the desktop's CMake
// fetches, each against its own section.
//   node tools/notices/check.mjs --check   (report unlisted packages, exit 1)
import { readdirSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
export const NOTICES = 'THIRD_PARTY_NOTICES.md';

export const goModules = (text) =>
  [...text.matchAll(/^\s*(?:require\s+)?([a-z0-9.-]+\.[a-z]+\/\S+)\s+v\S+/gm)].map((m) => m[1]);

// Every [[package]] but the crate itself, which has no `source`.
export const cargoCrates = (text) =>
  text.split('[[package]]').slice(1).filter((b) => /^source = /m.test(b))
    .map((b) => b.match(/^name = "([^"]+)"/m)[1]);

export const nugetPackages = (text) =>
  Object.values(JSON.parse(text).dependencies ?? {}).flatMap((deps) =>
    Object.entries(deps).filter(([, d]) => d.type !== 'Project').map(([name]) => name));

export const section = (text, surface) => {
  const at = text.search(new RegExp(`^## ${surface}\\b`, 'm'));
  if (at < 0) return null;
  const end = text.slice(at + 3).search(/^## /m);
  return text.slice(at, end < 0 ? undefined : at + 3 + end);
};

// The dependencies cli/build.zig.zon fetches, by their key.
export const zigDependencies = (text) =>
  [...text.matchAll(/^\s*\.(\w+)\s*=\s*\.\{\s*\n(?:\s*\/\/.*\n)*\s*\.url\s*=/gm)].map((m) => m[1]);

// What the desktop's CMake pulls in: each FetchContent it declares by name, each `name|url|hash`
// row of a fetched list, and each package it finds.
export const cmakeDependencies = (text) => [
  ...[...text.matchAll(/FetchContent_Declare\(\s*(\w+)\b(?!\$)/g)].map((m) => m[1]).filter((n) => !n.endsWith('_')),
  ...[...text.matchAll(/"(\w+)\|https?:\/\//g)].map((m) => m[1]),
  ...[...text.matchAll(/find_package\(\s*(\w+)/g)].map((m) => m[1]),
];

// The component cell of each table row: a name in prose or in a licence cell lists nothing.
const components = (sectionText) => sectionText.split('\n')
  .filter((line) => line.startsWith('|') && !/^\|\s*(?:-|Component\b)/.test(line))
  .map((line) => line.split('|')[1]);

const tokens = (cell) => new Set(cell.split(/[\s,()[\]`]+/).filter(Boolean));

// Listed by its full name, a Go module by its last path segment, or a dotted .NET name as a
// prefix row (`Microsoft.Extensions Logging, Logging.Console`) holding the remainder.
export const listed = (name, sectionText) => {
  const rows = components(sectionText).map(tokens);
  const last = name.replace(/\/v\d+$/, '').split('/').pop();
  if (rows.some((t) => t.has(name) || (name.includes('/') && t.has(last)))) return true;
  const parts = name.split('.');
  return parts.slice(1).some((_, i) => {
    const [head, rest] = [parts.slice(0, i + 1).join('.'), parts.slice(i + 1).join('.')];
    return rows.some((t) => t.has(head) && t.has(rest));
  });
};

// A fetched library is listed by the name it is written with (`Mbed TLS`, `Qt 6`) or by the last
// segment of the link beside it (`…/nothings/stb`).
const flat = (s) => s.toLowerCase().replace(/[^a-z0-9]/g, '');
export const listedComponent = (name, sectionText) => components(sectionText).some((cell) => {
  const links = [...cell.matchAll(/\]\(([^)]+)\)/g)].map((m) => flat(m[1].replace(/\/+$/, '').split('/').pop()));
  const names = cell.replace(/\]\([^)]*\)/g, '').split(/,|—|\u2013/).map(flat);
  return links.includes(flat(name)) || names.includes(flat(name));
});

const botLocks = (root) => {
  const src = path.join(root, 'bot/src');
  return readdirSync(src).map((d) => `bot/src/${d}/packages.lock.json`)
    .filter((rel) => { try { readFileSync(path.join(root, rel)); return true; } catch { return false; } });
};

export const run = (root = ROOT) => {
  const read = (rel) => readFileSync(path.join(root, rel), 'utf8');
  const notices = read(NOTICES);
  const sources = [
    ['server', 'server/go.mod', goModules],
    ['mcp', 'mcp/Cargo.lock', cargoCrates],
    ...botLocks(root).map((rel) => ['bot', rel, nugetPackages]),
    ['cli', 'cli/build.zig.zon', zigDependencies, listedComponent],
    ['desktop', 'desktop/CMakeLists.txt', cmakeDependencies, listedComponent],
    ['desktop', 'desktop/cmake/StencilPairRadios.cmake', cmakeDependencies, listedComponent],
  ];
  const problems = [];
  for (const [surface, rel, parse, isListed = listed] of sources) {
    const text = section(notices, surface);
    if (!text) { problems.push(`${NOTICES}: no "## ${surface}" section`); continue; }
    for (const name of new Set(parse(read(rel)))) {
      if (!isListed(name, text)) problems.push(`${rel}: ${name} is not listed under "## ${surface}"`);
    }
  }
  return { problems: [...new Set(problems)] };
};

if (import.meta.url === pathToFileURL(process.argv[1] || '').href) {
  if ((process.argv[2] ?? '--check') !== '--check') {
    console.error('usage: node tools/notices/check.mjs [--check]');
    process.exit(2);
  }
  const { problems } = run();
  for (const p of problems) console.log(`  ${p}`);
  console.log(`notices: ${problems.length} unlisted`);
  process.exit(problems.length ? 1 : 0);
}
