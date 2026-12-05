// Import-shadow lint for browser/js: no `let`/`const`/`var`/`function` (or destructured) binding may reuse
// the name of something the same module imports. A shadowing local hides the import for the rest of
// its scope, so a later call reaches the local instead (confirmModal's picker once called `null`).
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const JS = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'js');

const walk = (dir, out = []) => {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) { if (e.name !== 'wasm' && e.name !== 'node_modules') walk(p, out); }
    else if (e.name.endsWith('.js')) out.push(p);
  }
  return out;
};

const importedNames = (src) => {
  const names = new Set();
  for (const m of src.matchAll(/^\s*import\s+([\s\S]*?)\s+from\s*['"]/gm)) {
    const clause = m[1];
    const braces = clause.match(/\{([^}]*)\}/);
    if (braces) {
      for (const part of braces[1].split(',')) {
        const name = part.trim().split(/\s+as\s+/).pop().trim();
        if (name) names.add(name);
      }
    }
    const head = clause.replace(/\{[^}]*\}/, '').split(',').map((s) => s.trim()).filter(Boolean);
    for (const h of head) names.add(h.replace(/^\*\s+as\s+/, ''));
  }
  return names;
};

const declaredNames = (line) => {
  const out = [];
  for (const m of line.matchAll(/\b(?:let|const|var|function)\s+([A-Za-z_$][\w$]*)/g)) out.push(m[1]);
  for (const m of line.matchAll(/\b(?:let|const|var)\s+\{([^}]+)\}\s*=/g)) {
    for (const part of m[1].split(',')) out.push(part.split(':').pop().split('=')[0].trim());
  }
  for (const m of line.matchAll(/\b(?:let|const|var)\s+\[([^\]]+)\]\s*=/g)) {
    for (const part of m[1].split(',')) out.push(part.split('=')[0].trim().replace(/^\.\.\./, ''));
  }
  return out;
};

export const shadowedImports = (src) => {
  const imported = importedNames(src);
  const hits = [];
  src.split('\n').forEach((line, i) => {
    if (/^\s*(import|export\s*\{|\/\/|\*)/.test(line)) return;
    for (const name of declaredNames(line)) if (imported.has(name)) hits.push(`${i + 1}: ${name}`);
  });
  return hits;
};

test('the lint sees a local that redeclares an imported name', () => {
  const src = "import { pick, other as alias } from './x.js';\nimport dflt from './y.js';\n" +
              'function f() {\n  let pick = null;\n  const { a: alias } = o;\n  const [dflt] = xs;\n}\n';
  assert.deepEqual(shadowedImports(src), ['4: pick', '5: alias', '6: dflt']);
});

// Frozen: sites the tree still has, owned outside js/ui. It only shrinks.
const KNOWN = new Set();

test('no browser/js module declares a binding that shadows one of its own imports', () => {
  const found = [];
  for (const file of walk(JS)) {
    for (const hit of shadowedImports(fs.readFileSync(file, 'utf8'))) {
      const site = `${path.relative(JS, file)}:${hit}`;
      if (!KNOWN.has(`${path.relative(JS, file)} ${hit.split(': ')[1]}`)) found.push(site);
    }
  }
  assert.deepEqual(found, [], 'rename the local; the import is unreachable below it');
});
