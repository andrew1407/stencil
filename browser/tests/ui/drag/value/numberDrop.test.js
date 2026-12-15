// A thickness or point-size number dragged (js/ui/drag/value/numberDrag.js): onto the canvas every
// line takes it as its own kind; onto the other toolbar field it becomes the default with no history
// step; onto a row's cell or a title it sets that target's kind, cross-kind included; it is clamped to
// the target's range, a target already holding it lights but takes nothing, a drop is one undo step, and Escape or a
// drop elsewhere changes nothing.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { rig, ln, glow, snap, sizes } from '../../../helpers/valueDragRig.js';
import { numberDragHooks, wireNumberDrag } from '../../../../js/ui/drag/value/numberDrag.js';
import { numberSourceOf } from '../../../../js/ui/drag/value/numberTargets.js';
import { endDragPreview } from '../../../../js/core/app/dragPreview.js';
import constants from '../../../../../common/config/constants.json' with { type: 'json' };

const { thickMax, pointMax } = constants.LIMITS;
const hooks = (r, el) => numberDragHooks(r.app, el, { chipFor: () => r.chip, doc: r.doc });
const at = (target) => ({ x: 50, y: 50, target });

for (const [id, prop, other] of [['line-thickness', 'thickness', 'pointSize'], ['point-size', 'pointSize', 'thickness']]) {
  test(`the toolbar's ${prop} onto the canvas: hover previews every line, leaving restores, a drop is one step`, (t) => {
    const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 6, pointSize: 7 });
    const lines = r.app.lines;
    const before = snap(r.app);
    const h = hooks(r, r.$(id));
    assert.equal(h.start(at(null)), true);
    assert.equal(glow(r.$('vp')), 'on');
    h.move(at(r.$('vp')));
    assert.deepEqual(sizes(r.app, prop), prop === 'thickness' ? [6, 6] : [7, 7]);
    assert.equal(snap({ lines }), before, 'the preview paints a copy');
    h.move(at(r.$('elsewhere')));
    assert.equal(snap(r.app), before);
    h.move(at(r.$('vp')));
    h.drop(at(r.$('vp')));
    assert.deepEqual(sizes(r.app, prop), prop === 'thickness' ? [6, 6] : [7, 7]);
    assert.deepEqual(sizes(r.app, other), prop === 'thickness' ? [4, 5] : [2, 3], 'the other size stays');
    assert.equal(r.steps(), 1);
    assert.equal(glow(r.$('vp')), '');
  });
}

test('one toolbar field onto the other, both ways: shown on hover, set on drop, no history step', (t) => {
  const r = rig(t, [ln(2, 4)], { thickness: 6, pointSize: 9 });
  let h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  assert.equal(glow(r.$('point-size')), 'on');
  h.move(at(r.$('point-size')));
  assert.equal(r.$('point-size').value, '6');
  assert.equal(glow(r.$('point-size')), 'over');
  h.move(at(r.$('elsewhere')));
  assert.equal(r.$('point-size').value, '9', 'leaving puts the field back');
  h.drop(at(r.$('point-size')));
  assert.deepEqual(r.sets, ['pointSize:6']);
  h = hooks(r, r.$('point-size'));
  r.$('point-size').value = '12';
  h.start(at(null));
  h.drop(at(r.$('line-thickness')));
  assert.deepEqual(r.sets, ['pointSize:6', 'thickness:12']);
  assert.equal(r.steps(), 0);
  assert.deepEqual(sizes(r.app, 'thickness'), [2], 'no line changes');
});

test('a value is clamped to the target it lands on', (t) => {
  const r = rig(t, [ln(2, 4)], { thickness: 2, pointSize: 5000 });
  const h = hooks(r, r.$('point-size'));
  h.start(at(null));
  h.drop(at(r.$('line-thickness')));
  assert.deepEqual(r.sets, [`thickness:${thickMax}`]);
  const big = rig(t, [ln(2, 4)], { pointSize: 5000 });
  const g = hooks(big, big.$('point-size'));
  g.start(at(null));
  g.drop(at(big.title('line')));
  assert.deepEqual(sizes(big.app, 'thickness'), [thickMax]);
  big.$('point-size').value = '5000';
  const k = hooks(big, big.$('point-size'));
  k.start(at(null));
  k.drop(at(big.$('vp')));
  assert.deepEqual(sizes(big.app, 'pointSize'), [pointMax]);
});

test('a target already holding the value lights, previews no change, and takes nothing', (t) => {
  const r = rig(t, [ln(4, 4), ln(4, 4)], { thickness: 4, pointSize: 4 });
  const before = snap(r.app);
  const targets = [r.$('point-size'), r.$('vp'), r.title('line'), r.title('point'), r.cell(0, 'thickness'), r.cell(1, 'pointSize')];
  let h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  assert.deepEqual(targets.map(glow), ['on', 'on', 'on', 'on', 'on', 'on']);
  h.cancel();
  for (const target of targets) {
    const shown = target.textContent;
    h = hooks(r, r.$('line-thickness'));
    h.start(at(null));
    h.move(at(target));
    assert.equal(snap(r.app), before, 'the hover preview shows no change');
    h.drop(at(target));
    assert.equal(target.textContent, shown);
  }
  assert.equal(snap(r.app), before);
  assert.equal(r.$('point-size').value, '4');
  assert.equal(r.steps(), 0);
  assert.deepEqual(r.sets, []);
});

test('a row\'s point size onto another row\'s thickness cell: cross-kind, previewed, one step', (t) => {
  const r = rig(t, [ln(2, 7), ln(3, 5)]);
  const lines = r.app.lines;
  const h = hooks(r, r.cell(0, 'pointSize'));
  h.start(at(null));
  const target = r.cell(1, 'thickness');
  assert.equal(glow(target), 'on');
  assert.equal(glow(r.cell(0, 'pointSize')), '', 'the source is no target');
  h.move(at(target));
  assert.equal(target.textContent, '7');
  assert.equal(r.app.lines[1].thickness, 7, 'the canvas shows the line');
  assert.equal(lines[1].thickness, 3);
  h.move(at(r.$('elsewhere')));
  assert.equal(target.textContent, '3');
  assert.equal(r.app.lines, lines);
  h.move(at(target));
  h.drop(at(target));
  assert.deepEqual(sizes(r.app, 'thickness'), [2, 7]);
  assert.deepEqual(sizes(r.app, 'pointSize'), [7, 5]);
  assert.equal(r.steps(), 1);
});

test('the toolbar thickness onto the "Point" title sets every point size, and onto "Line" every thickness', (t) => {
  const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 9 });
  let h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  h.move(at(r.title('point')));
  assert.deepEqual(sizes(r.app, 'pointSize'), [9, 9]);
  h.drop(at(r.title('point')));
  assert.deepEqual(sizes(r.app, 'pointSize'), [9, 9]);
  assert.deepEqual(sizes(r.app, 'thickness'), [2, 3]);
  assert.equal(r.steps(), 1);
  h = hooks(r, r.cell(1, 'pointSize'));
  h.start(at(null));
  h.drop(at(r.title('line')));
  assert.deepEqual(sizes(r.app, 'thickness'), [9, 9]);
  assert.equal(r.steps(), 2);
});

test('Escape, a drop elsewhere or on the source change nothing', (t) => {
  const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 9 });
  const before = snap(r.app);
  for (const end of [(h) => h.cancel(), (h) => h.drop(at(r.$('elsewhere'))), (h) => h.drop(at(r.$('line-thickness')))]) {
    const h = hooks(r, r.$('line-thickness'));
    h.start(at(null));
    h.move(at(r.$('vp')));
    assert.notEqual(snap(r.app), before);
    end(h);
    assert.equal(snap(r.app), before);
    assert.equal(glow(r.$('vp')), '');
    assert.equal(glow(r.title('line')), '');
  }
  assert.equal(r.steps(), 0);
  assert.deepEqual(r.sets, []);
  assert.equal(r.chip.gone, true);
});

test('a row cell left straight for the canvas in one move takes its preview back first', (t) => {
  const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 6 });
  const before = snap(r.app);
  const h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  h.move(at(r.cell(1, 'thickness')));
  h.move(at(r.$('vp')));
  assert.deepEqual(sizes(r.app, 'thickness'), [6, 6]);
  assert.equal(r.app.previewHeld, true, 'saves stay held under the canvas preview');
  h.move(at(r.$('elsewhere')));
  assert.equal(snap(r.app), before, 'the cell\'s preview does not leak into the lines');
  h.cancel();
  assert.equal(r.steps(), 0);
});

test('a preview a change from outside took back shows again at the next move, on the canvas and a cell', (t) => {
  const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 6 });
  const h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  for (const [el, want] of [[r.$('vp'), [6, 6]], [r.cell(1, 'thickness'), [2, 6]]]) {
    h.move(at(el));
    endDragPreview(r.app);
    assert.deepEqual(sizes(r.app, 'thickness'), [2, 3], 'taken back');
    h.move(at(el));
    assert.deepEqual(sizes(r.app, 'thickness'), want, 'shown again');
  }
  h.cancel();
  assert.deepEqual(sizes(r.app, 'thickness'), [2, 3]);
});

test('a read-only comparison lights no line target; the toolbar default still takes it', (t) => {
  const r = rig(t, [ln(2, 4), ln(3, 5)], { thickness: 9, readOnly: true });
  const h = hooks(r, r.$('line-thickness'));
  h.start(at(null));
  assert.deepEqual([glow(r.$('vp')), glow(r.title('line')), glow(r.cell(0, 'thickness')), glow(r.$('point-size'))], ['', '', '', 'on']);
  h.cancel();
});

test('a cell with its editor open, or another cell, lifts no number', (t) => {
  const r = rig(t, [ln(2, 4)]);
  assert.equal(numberSourceOf(r.app, r.cell(0, 'thickness'))?.prop, 'thickness');
  assert.equal(numberSourceOf(r.app, r.doc.querySelector('.lines-swatch')), null);
  r.cell(0, 'thickness').innerHTML = '<input class="lines-num-input">';
  assert.equal(numberSourceOf(r.app, r.cell(0, 'thickness')), null);
});

test('a number is wired as a drag source on its first press, once; other presses wire nothing', (t) => {
  const r = rig(t, [ln(2, 4)]);
  wireNumberDrag(r.app, r.doc);
  const [capture] = r.doc.listeners('pointerdown');
  const press = (el) => capture.fn({ target: el });
  press(r.$('elsewhere'));
  assert.equal(r.$('elsewhere').listeners('pointerdown').length, 0);
  press(r.cell(0, 'pointSize'));
  press(r.cell(0, 'pointSize'));
  press(r.$('line-thickness'));
  assert.equal(r.cell(0, 'pointSize').listeners('pointerdown').length, 1);
  assert.equal(r.$('line-thickness').listeners('pointerdown').length, 1);
  assert.equal(r.cell(0, 'pointSize').listeners('dblclick').length, 0, 'the double-click edit stays the list\'s');
});
