// The Points / Lines checks dragged by their label onto the canvas (js/ui/bindings/controls/toolbarDrags.js
// canvasChecks), through the real drag machine and the real preview: hovering shows the canvas toggled
// while the box and the saved setting stay, a drop off the canvas or Escape changes nothing, a drop on
// it toggles once and records no history step. Desktop twin: MainWindow.dragPreview.gui.cpp.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createStubElement } from '../../helpers/dom.js';
import { createIconDrag } from '../../../js/ui/drag/iconDrag.js';
import { canvasDropHooks } from '../../../js/ui/drag/canvasDrop.js';
import { canvasChecks, CANVAS_CHECKS } from '../../../js/ui/bindings/controls/toolbarDrags.js';

const LABEL = { left: 100, top: 10, right: 160, bottom: 30 };

const rig = (id) => {
  const saved = { showPoints: true, showLines: true };
  const log = { history: 0, saves: 0 };
  const app = {
    ...saved, lines: [{ points: [{ x: 1, y: 1 }, { x: 2, y: 2 }] }], selectedLineIdx: -1,
    settings: {
      preview: (k, v) => { app[k] = v; },
      set: (k, v) => { app[k] = v; saved[k] = v; log.saves += 1; },
    },
    saveHistory: () => { log.history += 1; },
    renderer: { redraw() {} },
  };
  const els = new Map();
  for (const [boxId, key] of CANVAS_CHECKS) {
    const label = createStubElement('label');
    const box = createStubElement('input', { id: boxId, closest: (sel) => (sel === 'label' ? label : null) });
    box.checked = true;
    box.click = () => { box.checked = !box.checked; app.settings.set(key, box.checked); };
    els.set(boxId, box);
  }
  const [, label, opts] = canvasChecks(app, { $: (x) => els.get(x) ?? null }).find(([x]) => x === id);
  const picture = createStubElement('canvas');
  const vp = createStubElement('div', { contains: (n) => n === vp || n === picture });
  const page = createStubElement('div');
  // The canvas fills x ≥ 400; the page is everything else.
  const m = createIconDrag({ ...canvasDropHooks({ frame: () => vp, ...opts }), originRect: () => LABEL,
    targetAt: (x) => (x >= 400 ? picture : page) });
  return { app, saved, log, box: els.get(id), label, m };
};

for (const [id, key] of CANVAS_CHECKS) {
  test(`${id}: the canvas previews it toggled; the box and the saved setting stay until the drop`, () => {
    const { app, saved, box, label, m } = rig(id);
    assert.ok(label, 'the label is what drags');
    m.press(120, 20);
    m.move(500, 300);
    assert.equal(app[key], false, 'the canvas shows it off');
    assert.equal(box.checked, true);
    assert.equal(saved[key], true);
    m.move(300, 300);
    assert.equal(app[key], true, 'leaving the canvas puts it back');
    m.move(500, 300);
    assert.equal(app[key], false, 'and re-entering shows it again');
    m.abort();
  });

  test(`${id}: released off the canvas, or Escape, nothing toggles`, () => {
    const { app, saved, log, box, m } = rig(id);
    m.press(120, 20);
    m.move(500, 300);
    m.release(300, 300);
    m.press(120, 20);
    m.move(500, 300);
    m.abort();
    assert.deepEqual([app[key], box.checked, saved[key], log.saves], [true, true, true, 0]);
  });

  test(`${id}: dropped on the canvas it toggles once, box and setting together, and no undo step`, () => {
    const { app, saved, log, box, m } = rig(id);
    m.press(120, 20);
    m.move(500, 300);
    m.release(520, 310);
    assert.deepEqual([app[key], box.checked, saved[key], log.saves], [false, false, false, 1]);
    assert.equal(log.history, 0, 'a view switch, never a history step');
    assert.equal(app.lines.length, 1, 'the lines the preview copied are the project\'s again');
  });
}

test('a disabled check does not drag: its options follow the box', () => {
  const box = createStubElement('input', { closest: () => createStubElement('label') });
  const [[, , opts]] = canvasChecks({}, { $: (x) => (x === 'show-points' ? box : null) });
  assert.equal(opts.enabled(), true);
  box.disabled = true;
  assert.equal(opts.enabled(), false);
});
