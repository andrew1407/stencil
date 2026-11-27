// The shared tables the extension ships outside its parser, in src/config/: a .vsix cannot reach
// common/, so each is a checked-in copy, byte-equal to its common/config/ original (tools/twins.json).
// The parser's own data is pinned with the parser copy, in parserParity.test.js.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const DATA = [['about.json', '../../common/config/about.json', '../src/config/about.json']];

for (const [name, originalPath, copyPath] of DATA) {
  test(`src/config/${name} is byte-identical to its common/config original`, () => {
    const original = readFileSync(new URL(originalPath, import.meta.url));
    assert.ok(original.equals(readFileSync(new URL(copyPath, import.meta.url))),
      `${name} drifted from common/config/ — edit the original, then node tools/syncTwins.mjs`);
  });
}
