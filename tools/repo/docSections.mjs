// ── docSections: does every surface ARCHITECTURE.md carry the eight sections, in order? ────
// Reads the `##` headings outside fenced blocks of every ARCHITECTURE.md below the root (the root
// one is the system design) and holds them to SECTIONS, exactly and in order (.claude/rules/docs.md).
//   node tools/repo/docSections.mjs [--check]   (--check exits 1 on a doc out of form)
import { pathToFileURL } from 'node:url';
import { listFiles, mapLimit, readText, repoRoot } from './io.mjs';

export const SECTIONS = Object.freeze(['Layers', 'Where things go', 'Entities', 'Patterns', 'Design',
  'Concurrency', 'Rules', 'Tests']);

export const isSurfaceDoc = (file) => file.endsWith('/ARCHITECTURE.md');

export const headingsOf = (md) => {
  const out = [];
  let fence = null;
  for (const line of md.split('\n')) {
    const f = /^\s*(`{3,}|~{3,})/.exec(line);
    if (f) { if (!fence) fence = f[1][0]; else if (f[1][0] === fence) fence = null; continue; }
    const h = !fence && /^##\s+(.+?)\s*#*\s*$/.exec(line);
    if (h) out.push(h[1]);
  }
  return out;
};

// One line per way the headings differ from SECTIONS; [] when they match.
export const sectionFaults = (md) => {
  const got = headingsOf(md);
  if (got.join('\n') === SECTIONS.join('\n')) return [];
  const faults = [
    ...SECTIONS.filter((s) => !got.includes(s)).map((s) => `missing "${s}"`),
    ...got.filter((s) => !SECTIONS.includes(s)).map((s) => `extra "${s}"`),
    ...got.filter((s, i) => got.indexOf(s) !== i).map((s) => `repeated "${s}"`),
  ];
  return faults.length ? faults : [`out of order: ${got.join(' · ')}`];
};

export const scan = async (root) => {
  const docs = (await listFiles(root)).filter(isSurfaceDoc).sort();
  const faults = await mapLimit(docs, async (doc) => sectionFaults(await readText(root, doc)).map((fault) => ({ doc, fault })));
  return faults.flat();
};

if (import.meta.url === pathToFileURL(process.argv[1] || '').href) {
  const faults = await scan(await repoRoot());
  for (const f of faults) console.log(`${f.doc}  ${f.fault}`);
  console.log(`docSections: ${faults.length} fault${faults.length === 1 ? '' : 's'}`);
  process.exit(process.argv.includes('--check') && faults.length ? 1 : 0);
}
