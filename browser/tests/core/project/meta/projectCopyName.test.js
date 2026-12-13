// "Make a copy" naming — mirrored case for case by core/tests/state/ProjectsStore.test.cpp: the
// 80 cap counts characters on both sides, as each side's validateName does.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { copySuffixName, validateName } from '../../../../js/core/project/meta/projectNaming.js';

const metas = (...names) => names.map((name, i) => ({ id: `p${i}`, name }));

const CASES = [
  ['first copy takes the bare suffix', metas('photo'), 'photo', 'photo-copy'],
  ['a taken -copy moves to (1)', metas('photo', 'photo-copy'), 'photo', 'photo-copy(1)'],
  ['numbering fills the lowest gap', metas('photo-copy', 'photo-copy(1)', 'photo-copy(3)'), 'photo', 'photo-copy(2)'],
  ['copying a copy strips its suffix', metas('photo', 'photo-copy'), 'photo-copy', 'photo-copy(1)'],
  ['copying a numbered copy strips it too', metas('photo-copy', 'photo-copy(1)', 'photo-copy(2)'), 'photo-copy(2)', 'photo-copy(3)'],
  ['taken is trimmed and case-insensitive', metas('  PHOTO-COPY '), 'photo', 'photo-copy(1)'],
  ['the source name is trimmed', metas(), '  photo  ', 'photo-copy'],
  ['an empty name copies as Untitled', metas(), '   ', 'Untitled-copy'],
  ['a bare suffix copies as Untitled', metas(), '-copy(4)', 'Untitled-copy'],
  ['only the trailing suffix goes', metas(), 'a-copy b', 'a-copy b-copy'],
];

for (const [name, list, source, want] of CASES) {
  test(`copySuffixName: ${name}`, () => assert.equal(copySuffixName(list, source), want));
}

test('copySuffixName: a long base is cut so the whole name fits 80 characters', () => {
  const long = 'x'.repeat(100);
  const first = copySuffixName(metas(), long);
  assert.equal(first, 'x'.repeat(75) + '-copy');
  assert.equal(first.length, 80);
  const second = copySuffixName(metas(first), long);
  assert.equal(second, 'x'.repeat(72) + '-copy(1)');
  assert.equal(second.length, 80);
  // The cut counts characters: the 75th stays whole, and nothing after it.
  assert.equal(copySuffixName(metas(), 'x'.repeat(74) + 'étail'), 'x'.repeat(74) + 'é-copy');
});

test('a name is measured in characters: a letter outside the basic plane counts once, and is never split', () => {
  assert.equal(copySuffixName(metas(), 'x'.repeat(74) + '😀tail'), 'x'.repeat(74) + '😀-copy');
  assert.equal(validateName([], '😀'.repeat(80)).ok, true);
  assert.equal(validateName([], '😀'.repeat(81)).ok, false);
  assert.equal(validateName([], 'Ж'.repeat(80)).ok, true);
  assert.equal(validateName([], 'Ж'.repeat(81)).ok, false);
});
