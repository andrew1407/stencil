// Unit tests for the pure live-file-sync classifier (js/core/remote/stencilSync.js).
// The controller itself is DOM/File-System-Access-bound; this pins the branch logic that
// decides apply-vs-prompt when the linked .stencil changes.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { classifyFileChange } from '../../../js/core/remote/stencilSync.js';

// [baseline, editor, file, verdict, why]
const CHANGES = [
  ['A', 'A', 'A', 'none', 'nothing changed'],
  ['A', 'B', 'A', 'local', 'only the editor changed: autosave pushes it'],
  ['A', 'A', 'C', 'external', 'only the file changed: applied in place'],
  ['A', 'B', 'C', 'conflict', 'both changed since the baseline: prompt'],
  // Both moved to "B" independently: content alone cannot tell they agree (the caller re-serializes),
  // so both-changed = conflict is the safe call.
  ['A', 'B', 'B', 'conflict', 'the same edit on both sides'],
];

test('classifyFileChange: none, local, external or conflict from what moved since the baseline', () => {
  for (const [base, editor, file, want, why] of CHANGES) assert.equal(classifyFileChange(base, editor, file), want, why);
});
