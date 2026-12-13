// The duplicate-name fold the core ports (core/state/nameFold.cpp): every name in
// common/fixtures/text/nameFold.json must fold, on THIS runtime, to the string Node recorded and
// the core walker (core/tests/state/nameFold.test.cpp) checks, and the generated tables must be fresh.
import { test } from 'node:test';
import assert from 'node:assert';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { nameExists } from '../../../../js/core/project/meta/projectNaming.js';

const ROOT = fileURLToPath(new URL('../../../../../', import.meta.url));
const { cases } = JSON.parse(readFileSync(`${ROOT}common/fixtures/text/nameFold.json`, 'utf8'));
// The tables name the Unicode version they were read off; another runtime's case data may differ.
const generatedFrom = /from Unicode (\S+)/.exec(readFileSync(`${ROOT}core/state/generated/nameFoldTables.hpp`, 'utf8'))[1];
const skip = generatedFrom === process.versions.unicode ? false : `tables from Unicode ${generatedFrom}, this runtime has ${process.versions.unicode}`;

test('every corpus name folds here exactly as the core is held to', { skip }, () => {
  assert.ok(cases.length >= 30);
  for (const { name, fold } of cases) {
    assert.strictEqual(String(name).trim().toLowerCase(), fold, JSON.stringify(name.slice(0, 40)));
    assert.strictEqual(nameExists([{ id: 'a', name }], fold), fold !== '', 'nameExists folds the same way');
  }
});

test('the core tables are the ones this runtime generates', { skip }, () => {
  const out = execFileSync(process.execPath, [`${ROOT}tools/unicode/genNameFold.mjs`, '--check'], { encoding: 'utf8' });
  assert.match(out, /genNameFold: 0 stale/);
});
