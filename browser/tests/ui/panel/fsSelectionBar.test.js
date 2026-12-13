// The fullscreen mirror of the "Selected Line:" bar (panel/selectionPanel.js syncFsSelectionPanel): the markup it
// builds from a line, and that each of its controls edits the selected line and the docked bar's twin field.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installDustDom } from '../../helpers/dustRig.js';
import { createStubElement } from '../../helpers/dom.js';

const dust = installDustDom({ docOpts: { autoCreateById: true } });
const { syncFsSelectionPanel } = await import('../../../js/ui/panel/selectionPanel.js');
const { setMotionPrefs } = await import('../../../js/ui/motion/motionPrefs.js');
const { NO_FILL } = await import('../../../js/utils.js');
setMotionPrefs({ mode: 'none' });

// The overlay keeps the markup it was given and hands out one control per id the wiring asks for;
// a control the markup does not hold is not there to find.
const mount = (line, { fullscreen = true, app: over = {} } = {}) => {
  dust.reset();
  dust.doc.els.clear();
  dust.doc.body.classList.toggle('fullscreen-mode', fullscreen);
  const controls = new Map();
  const panel = dust.doc.register('fs-selection-panel', createStubElement('div', {
    querySelector: (sel) => {
      const id = sel.slice(1);
      if (!panel.innerHTML.includes(`id="${id}"`)) return null;
      if (!controls.has(id)) controls.set(id, createStubElement('input', { id }));
      return controls.get(id);
    },
  }));
  panel.style.display = 'none';
  const app = {
    pointSize: 4, defaultFillColor: '#336699', lines: [line], selectedLineIdx: 0, commits: 0, deselected: 0,
    compareReadOnly: () => false, renderer: { redraw() {} },
    saveHistory() { app.commits += 1; },
    deselectLine() { app.deselected += 1; },
    ...over,
  };
  syncFsSelectionPanel(app, line);
  const fire = (id, type, value) => {
    const el = panel.querySelector(`#${id}`);
    if (value !== undefined) el.value = value;
    el.dispatch(type);
  };
  return { panel, app, fire, main: (id) => dust.doc.getElementById(id) };
};

const plain = () => ({ color: '#ff0000', thickness: 2, style: 'solid', points: [] });

// A line arrives from a project file, a pasted layout or a peer: its strings reach the markup as text.
test('a hostile colour, size or fill is escaped in the overlay markup', () => {
  const hostile = '"><img src=x onerror=alert(1)>';
  const { panel } = mount({ ...plain(), color: hostile, pointColor: hostile, thickness: hostile, pointSize: hostile,
    style: hostile, locked: true, fillColor: hostile });
  assert.doesNotMatch(panel.innerHTML, /<img/, 'no element is made from a line value');
  const quoted = 'value="&quot;&gt;&lt;img src=x onerror=alert(1)&gt;"';
  for (const id of ['fs-sel-color', 'fs-sel-point-color', 'fs-sel-thickness', 'fs-sel-point-size', 'fs-sel-fill']) {
    assert.ok(panel.innerHTML.includes(`id="${id}" ${quoted}`), `${id} carries the value as an attribute`);
  }
  assert.doesNotMatch(panel.innerHTML, / selected/, 'and an unknown style selects no option');
});

test('the overlay shows the line: its colours, sizes and style, and a fill group only on a locked chain', () => {
  const open = mount({ ...plain(), style: 'dashed' });
  assert.equal(open.panel.style.display, 'block');
  assert.ok(open.panel.innerHTML.includes('id="fs-sel-color" value="#ff0000"'));
  assert.ok(open.panel.innerHTML.includes('id="fs-sel-point-color" value="#ff0000"'), 'the points follow the line colour');
  assert.ok(open.panel.innerHTML.includes('id="fs-sel-point-size" value="4"'), 'the document point size stands in');
  assert.ok(open.panel.innerHTML.includes('<option value="dashed" selected>'));
  assert.ok(!open.panel.innerHTML.includes('fs-sel-fill'), 'an open line has nothing to fill');
  const locked = mount({ ...plain(), locked: true, fillColor: '#11223344' });
  assert.ok(locked.panel.innerHTML.includes('id="fs-sel-fill" value="#11223344"'));
  assert.ok(locked.panel.innerHTML.includes('id="fs-sel-fill-clear"'));
});

test('outside fullscreen, or with nothing selected, the overlay builds nothing', () => {
  const docked = mount(plain(), { fullscreen: false });
  assert.equal(docked.panel.innerHTML, '');
  const none = mount(null);
  assert.equal(none.panel.innerHTML, '');
  assert.equal(none.panel.style.display, 'none');
});

test('a colour drag previews and its release commits, each mirrored to the docked bar', () => {
  const { app, fire, main } = mount(plain());
  const [line] = app.lines;
  fire('fs-sel-color', 'input', '#00ff00');
  assert.equal(line.color, '#00ff00');
  assert.equal(app.commits, 0, 'a drag is a preview');
  assert.equal(main('sel-color').value, '#00ff00');
  fire('fs-sel-color', 'change', '#0000ff');
  assert.equal(line.color, '#0000ff');
  assert.equal(app.commits, 1, 'the release is the one undo step');
  fire('fs-sel-point-color', 'change', '#abcdef');
  assert.equal(line.pointColor, '#abcdef');
  assert.equal(main('sel-point-color').value, '#abcdef');
});

test('thickness, point size and style edit the line and the docked fields', () => {
  const { app, fire, main } = mount(plain());
  const [line] = app.lines;
  fire('fs-sel-thickness', 'change', '7');
  fire('fs-sel-point-size', 'change', '9');
  fire('fs-sel-style', 'change', 'dotted');
  assert.deepEqual([line.thickness, line.pointSize, line.style], [7, 9, 'dotted']);
  assert.deepEqual([main('sel-thickness').value, main('sel-point-size').value, main('sel-style').value],
    ['7', '9', 'dotted']);
});

test('the fill field paints the chain, Clear empties it, and Deselect lets the line go', () => {
  const { app, fire, main } = mount({ ...plain(), locked: true, fillColor: '#112233' });
  const [line] = app.lines;
  fire('fs-sel-fill', 'change', '#445566');
  assert.equal(line.fillColor, '#445566');
  assert.equal(main('sel-fill').value, '#445566');
  fire('fs-sel-fill-clear', 'click');
  assert.equal(line.fillColor, NO_FILL);
  assert.equal(main('sel-fill').value, '#445566', 'the docked swatch keeps its last colour');
  fire('fs-sel-deselect', 'click');
  assert.equal(app.deselected, 1);
});
