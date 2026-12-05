// The core lowers, trims and splits on ASCII only (core/text.hpp), so its JS twins under
// js/core/{script,parse,settings} fold through parse/ascii.js or script/types.js asciiLower.
// A Unicode fold there is a wasm/JS split; the files with no core twin are a frozen allowance.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { asciiLower, asciiTrim, asciiWords, isAsciiBlank } from '../../js/core/parse/ascii.js';
import { parseDuration } from '../../js/core/parse/durationParser.js';
import { parseLengthToken, normalizePageSize } from '../../js/core/settings/units.js';
import { normalizePageFit } from '../../js/core/parse/pageFit.js';

const CORE = fileURLToPath(new URL('../../js/core/', import.meta.url));
const DIRS = ['script', 'parse', 'settings'];
const UNICODE_FOLD = /\.(toLowerCase|toUpperCase|trim|trimStart|trimEnd)\(\)|\\s/g;

// File → its Unicode folds, which only shrinks: the helpers themselves, and settings with no core twin.
const ALLOWANCE = Object.freeze({
  'parse/ascii.js': 1,
  'parse/validation.js': 1,
  'script/types.js': 1,
  'settings/accents.js': 9,
  'settings/controller.js': 5,
  'settings/notifyChannel.js': 2,
  'settings/registry.js': 3,
  'settings/toolbarLayout.js': 2,
});

test('no Unicode lower, trim or \\s under the core twins beyond the frozen allowance', () => {
  const found = {};
  for (const dir of DIRS) {
    for (const f of readdirSync(join(CORE, dir)).filter((n) => n.endsWith('.js'))) {
      const text = readFileSync(join(CORE, dir, f), 'utf8').replace(/^\s*\/\/.*$/gm, '');
      const n = (text.match(UNICODE_FOLD) ?? []).length;
      if (n) found[`${dir}/${f}`] = n;
    }
  }
  for (const [file, n] of Object.entries(found)) {
    assert.ok(n <= (ALLOWANCE[file] ?? 0), `${file} has ${n} Unicode fold(s), allowance ${ALLOWANCE[file] ?? 0}`);
  }
});

test('the helpers fold, trim and split on ASCII alone', () => {
  assert.equal(asciiLower('AbCKéÉ'), 'abcKéÉ');
  assert.equal(asciiTrim('  a b \t'), '  a b');
  assert.deepEqual(asciiWords(' 5 days  x '), ['5 days', 'x']);
  assert.ok(isAsciiBlank(' \t\r\n') && isAsciiBlank(undefined) && !isAsciiBlank(' '));
});

test('a duration, a length and a page name take ASCII whitespace and case only, as the core', () => {
  assert.equal(parseDuration('5 DAYS'), 5 * 86400000);
  assert.equal(parseDuration('5 days'), null);
  assert.equal(parseDuration('weeK'), null);
  assert.equal(parseLengthToken('3 cm').kind, 'cm');
  assert.equal(parseLengthToken('3 cm'), null);
  assert.equal(parseLengthToken(' 3cm'), null);
  assert.equal(normalizePageSize('a4'), 'A4');
  assert.equal(normalizePageSize(' a4'), null);
  assert.equal(normalizePageFit('PLACEPORTRAIT'), 'placePortrait');
});
