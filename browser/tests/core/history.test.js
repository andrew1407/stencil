import { test } from 'node:test';
import assert from 'node:assert';
import { readFileSync } from 'node:fs';
import { HistoryStack, MAX_STEPS, MAX_POINTS } from '../../js/core/historyStack.js';
import constants from '../../../common/config/constants.json' with { type: 'json' };

test('fresh stack cannot undo at base', () => {
    const h = new HistoryStack();
    assert.strictEqual(h.canUndo(), false);
    assert.strictEqual(h.canRedo(), false);
});

test('push deep-copies the snapshot (mutating original does not change stored)', () => {
    const h = new HistoryStack();
    const lines = [{ points: [{ x: 1, y: 2 }] }];
    h.push(lines);             // step 0
    h.push(lines);             // step 1 (so undo() returns the step-0 snapshot)
    lines[0].points[0].x = 999;
    const restored = h.undo(); // back to step 0
    assert.strictEqual(restored[0].points[0].x, 1);
});

test('undo returns prior snapshot; redo returns next; canRedo false at top', () => {
    const h = new HistoryStack();
    h.push([{ id: 'a' }]); // step 0
    h.push([{ id: 'b' }]); // step 1
    assert.strictEqual(h.canRedo(), false);
    const u = h.undo();    // step 0
    assert.deepStrictEqual(u, [{ id: 'a' }]);
    assert.strictEqual(h.canRedo(), true);
    const r = h.redo();    // step 1
    assert.deepStrictEqual(r, [{ id: 'b' }]);
    assert.strictEqual(h.canRedo(), false);
});

test('push after undo truncates the redo branch', () => {
    const h = new HistoryStack();
    h.push([{ id: 'a' }]); // 0
    h.push([{ id: 'b' }]); // 1
    h.push([{ id: 'c' }]); // 2
    h.undo();              // 1
    h.undo();              // 0
    h.push([{ id: 'd' }]); // 1 (truncates b,c... here from slice(0,1))
    assert.strictEqual(h.canRedo(), false);
    assert.strictEqual(h.historyStep, 1);
    assert.deepStrictEqual(h.history[1], [{ id: 'd' }]);
});

test('step-to-empty semantics: undo at step 0 → empty lines, step -1', () => {
    const h = new HistoryStack();
    h.push([{ id: 'a' }]); // step 0
    const u = h.undo();    // step 0 → [], step -1
    assert.deepStrictEqual(u, []);
    assert.strictEqual(h.historyStep, -1);
    assert.strictEqual(h.undo(), null); // nothing further
});

test('reset initializes from base lines', () => {
    const h = new HistoryStack();
    h.reset([{ id: 'x' }]); // lines.length > 0 → step 0
    assert.strictEqual(h.historyStep, 0);
    assert.strictEqual(h.canUndo(), true);
    h.reset([]);            // empty → step -1
    assert.strictEqual(h.historyStep, -1);
    assert.strictEqual(h.canUndo(), false);
});

test('explicit baseStep=0 on empty lines is a phantom-undo trap; callers must pass -1', () => {
    // The project-restore path (storage.js) forces an explicit baseStep. Passing 0 with no
    // lines seeds a phantom snapshot, so a brand-new/blank project shows an enabled Undo.
    const trap = new HistoryStack();
    trap.reset([], 0);
    assert.strictEqual(trap.canUndo(), true);  // the bug: undo available on a blank
    // The fix: guard the step (lines.length ? 0 : -1), so empty lines stay non-undoable.
    const fixed = new HistoryStack();
    fixed.reset([], [].length ? 0 : -1);
    assert.strictEqual(fixed.canUndo(), false);
    assert.strictEqual(fixed.canRedo(), false);
});

test('reset with empty lines leaves NO redo (no stray redo step after a blank)', () => {
    const h = new HistoryStack();
    h.push([{ id: 'a' }]);  // simulate prior edits
    h.reset([]);            // e.g. creating a blank image / fresh load
    assert.strictEqual(h.canUndo(), false);
    assert.strictEqual(h.canRedo(), false); // was true: phantom empty snapshot
    assert.strictEqual(h.redo(), null);
    // A real edit after reset still undoes back to empty and redoes forward.
    h.push([{ id: 'b' }]);
    assert.strictEqual(h.canUndo(), true);
    assert.deepStrictEqual(h.undo(), []);
    assert.strictEqual(h.canRedo(), true);
    assert.deepStrictEqual(h.redo(), [{ id: 'b' }]);
});

// Core parses no JSON, so MAX_STEPS is pinned in its header instead; this is the drift
// guard between that literal and the canonical LIMITS.historyMax.
test('the depth cap is one value: constants.json, the JS twin and the core header', () => {
    assert.strictEqual(constants.LIMITS.historyMax, 64);
    assert.strictEqual(MAX_STEPS, constants.LIMITS.historyMax);
    const hpp = readFileSync(new URL('../../../core/state/HistoryStack.hpp', import.meta.url), 'utf8');
    const found = /MAX_STEPS\s*=\s*(\d+)/.exec(hpp);
    assert.ok(found, 'core/state/HistoryStack.hpp must declare MAX_STEPS');
    assert.strictEqual(Number(found[1]), constants.LIMITS.historyMax);
});

test('the points budget is one value: constants.json, the JS twin and the core header', () => {
    assert.strictEqual(MAX_POINTS, constants.LIMITS.historyPointsMax);
    assert.ok(MAX_POINTS >= 2 * constants.LIMITS.layoutPointsMax, 'a full layout keeps one undo step');
    const hpp = readFileSync(new URL('../../../core/state/HistoryStack.hpp', import.meta.url), 'utf8');
    assert.strictEqual(Number(/MAX_POINTS\s*=\s*(\d+)/.exec(hpp)?.[1]), MAX_POINTS);
});

// Steps of 0.35 × the budget: the third push holds 1.05 × it, so the oldest goes and its view floors undo.
test('push keeps the points of every step under MAX_POINTS, oldest first, never the newest', () => {
    const big = (id) => ({ lines: [{ id, points: Array.from({ length: Math.ceil(MAX_POINTS * 0.35) }, (_, x) => ({ x, y: 0 })) }],
        cropRect: { x: id, y: 0, width: 1, height: 1 }, rotationQuarters: 0 });
    const h = new HistoryStack();
    h.push(big(0)); h.push(big(1));
    assert.strictEqual(h.history.length, 2);
    h.push(big(2));
    assert.deepStrictEqual(h.history.map((s) => s.lines[0].id), [1, 2]);
    assert.strictEqual(h.historyStep, 1);
    assert.deepStrictEqual(h.floor, { ...big(0), lines: [] }, 'the floor is the dropped step\'s view');
    const huge = { lines: [{ id: 3, points: Array.from({ length: MAX_POINTS + 1 }, () => ({ x: 0, y: 0 })) }] };
    h.push(huge);
    assert.strictEqual(h.history.length, 1, 'a step over the budget alone is still kept');
    assert.strictEqual(h.history[0].lines[0].id, 3);
});

test('push caps the depth at MAX_STEPS, evicting the oldest snapshot', () => {
    const h = new HistoryStack();
    for (let i = 0; i < MAX_STEPS; i++) h.push([{ id: i }]);
    assert.strictEqual(h.history.length, MAX_STEPS);
    assert.strictEqual(h.historyStep, MAX_STEPS - 1);

    // One past the cap: length holds, the cursor still names the snapshot just pushed,
    // and the oldest (id 0) is gone — the deepest undo now reaches id 1.
    h.push([{ id: MAX_STEPS }]);
    assert.strictEqual(h.history.length, MAX_STEPS);
    assert.strictEqual(h.historyStep, MAX_STEPS - 1);
    assert.deepStrictEqual(h.history[0], [{ id: 1 }]);
    assert.strictEqual(h.canRedo(), false);
    for (let i = 0; i < MAX_STEPS - 1; i++) h.undo();
    assert.strictEqual(h.historyStep, 0);
    assert.deepStrictEqual(h.undo(), []);   // past the front is still the step -1 stop
    assert.strictEqual(h.historyStep, -1);
    assert.deepStrictEqual(h.redo(), [{ id: 1 }]);
});

test('the cap holds over a long run and leaves redo reachable', () => {
    const h = new HistoryStack();
    for (let i = 0; i < MAX_STEPS * 3; i++) {
        h.push([{ id: i }]);
        assert.ok(h.history.length <= MAX_STEPS);
        assert.strictEqual(h.historyStep, h.history.length - 1);
    }
    h.undo();
    assert.strictEqual(h.canRedo(), true);
    assert.deepStrictEqual(h.redo(), [{ id: MAX_STEPS * 3 - 1 }]);
});

// Core's running-total case: a truncated redo branch and an evicted step stop counting, and a
// reset's base step starts the count.
test('the points kept follow truncation, eviction and reset', () => {
    const third = [{ points: Array.from({ length: Math.ceil(MAX_POINTS * 0.35) }, () => ({ x: 0, y: 0 })) }];
    const h = new HistoryStack();
    h.push(third); h.push(third);
    h.undo();
    h.push(third);
    assert.strictEqual(h.history.length, 2, 'the replaced redo step no longer counts');
    h.push(third);
    assert.strictEqual(h.history.length, 2);
    h.push([]);
    assert.strictEqual(h.history.length, 3, 'the evicted step no longer counts');
    h.reset(third);
    h.push(third);
    assert.strictEqual(h.history.length, 2);
    h.push(third);
    assert.strictEqual(h.history.length, 2);
    assert.strictEqual(h.historyStep, 1);
});

test('reset clamps an out-of-range base step to the one snapshot it keeps', () => {
    const high = new HistoryStack();
    high.reset([{ points: [{ x: 7, y: 0 }] }], 3);
    assert.strictEqual(high.historyStep, 0);
    assert.strictEqual(high.canRedo(), false);
    assert.deepStrictEqual(high.undo(), []);
    const low = new HistoryStack();
    low.reset([{ points: [{ x: 7, y: 0 }] }], -5);
    assert.strictEqual(low.historyStep, -1);
    assert.strictEqual(low.canUndo(), false);
    assert.strictEqual(low.redo(), null);
});
