// The Projects window's one-time open on an empty page (ui/projects/list/liveRefresh.js): it offers
// the list while a saved project is open in no tab, and stays shut when every one is open somewhere.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { opensAtBoot } from '../../../../js/ui/projects/list/liveRefresh.js';

test('three projects, three tabs holding them: nothing left to pick, the window stays shut', () => {
  assert.equal(opensAtBoot(['a', 'b', 'c'], ['a', 'b', 'c']), false);
});

test('three projects, two of them open in other tabs: one is left, the window opens', () => {
  assert.equal(opensAtBoot(['a', 'b', 'c'], ['a', 'b']), true);
  assert.equal(opensAtBoot(['a', 'b', 'c'], ['a', null, 'a']), true, 'two tabs on one project, an empty tab');
});

test('alone with saved projects it opens as before; with none saved there is nothing to show', () => {
  assert.equal(opensAtBoot(['a'], []), true);
  assert.equal(opensAtBoot([], []), false);
  assert.equal(opensAtBoot([], ['a']), false);
});

test('ids compare as strings, as the roster and the store spell them differently', () => {
  assert.equal(opensAtBoot([7], ['7']), false);
});
