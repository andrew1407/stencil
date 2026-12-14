// A selector's value dragged (js/ui/drag/value/selectDrag.js over selectTargets.js): the closed toolbar
// Line style lifts its value as a chip onto the canvas (every line, one step) or the selected-line bar's
// Style (that line, one step), the bar's onto the toolbar's (the default, no step); a list row lands on
// its own selector as its pick; a target holding the value lights but takes nothing; an open list lifts nothing; every
// end takes back the glow, the chip and the preview.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installMenuDom } from '../../../helpers/menuDom.js';
import { glow } from '../../../helpers/valueDragRig.js';
import { HistoryStack } from '../../../../js/core/historyStack.js';
import { litTargets } from '../../../../js/ui/drag/look/targets.js';
import { selectLiftHooks, selectRowHooks } from '../../../../js/ui/drag/value/selectDrag.js';
import { listDragOut } from '../../../../js/ui/drag/listItemDrag.js';
import { createDragPreview, PREVIEW } from '../../../../js/core/app/dragPreview.js';

const STYLES = '<option value="solid">Solid</option><option value="dashed">Dashed</option><option value="dotted">Dotted</option>';
const pts = [{ x: 1, y: 1 }, { x: 5, y: 5 }];
const ln = (style) => ({ points: structuredClone(pts), color: '#ff0000', thickness: 2, style });

const rig = (t, styles, { toolbar = 'solid', selected = 0, readOnly = false } = {}) => {
  const doc = installMenuDom();
  t.after(() => doc.restore());
  doc.body.innerHTML = `<span><select id="line-style" data-cs-enhanced="1">${STYLES}</select><button class="accent-dd-trigger" id="tb"></button></span>
    <select id="sel-style">${STYLES}</select><select id="image-filter"><option value="none">None</option><option value="invert">Invert</option></select>
    <div id="vp"></div><span id="elsewhere"></span>`;
  const $ = (id) => doc.getElementById(id);
  const history = new HistoryStack();
  const app = {
    lines: styles.map(ln), style: toolbar, imageFilter: 'none', history, selectedLineIdx: selected, selectedLines: [],
    currentLine: null, canvas: { closest: () => $('vp') }, compareReadOnly: () => readOnly, changes: { emit() {} },
    saveHistory: () => history.push({ lines: structuredClone(app.lines) }), showSelectionPanel(l) { $('sel-style').value = l.style; },
    settings: { preview: (k, v) => { app[k] = v; } }, renderer: { redraw() {} }, zoomPan: { viewAnchor: () => null },
  };
  $('line-style').value = toolbar;
  $('line-style').addEventListener('change', () => { app.style = $('line-style').value; });
  $('sel-style').value = styles[selected] ?? 'solid';
  $('sel-style').addEventListener('change', () => {
    app.lines = structuredClone(app.lines);
    app.lines[app.selectedLineIdx].style = $('sel-style').value;
    app.saveHistory();
  });
  $('image-filter').addEventListener('change', () => { app.imageFilter = $('image-filter').value; });
  const chips = [];
  const chipFor = (text) => { const c = { text, move() {}, destroy() { chips.splice(chips.indexOf(c), 1); } }; chips.push(c); return c; };
  const lift = (id, face = $(id)) => selectLiftHooks(app, $(id), face, { chipFor, doc });
  return { doc, $, app, chips, lift, steps: () => history.history.length, styles: () => app.lines.map((l) => l.style) };
};
const at = (target) => ({ x: 50, y: 50, target });
const idle = (r) => ({ lit: litTargets(), chips: r.chips.length, held: !!r.app.previewHeld });

test('the closed toolbar Line style onto the canvas: a chip of its label, every line previewed, one step', (t) => {
  const r = rig(t, ['dotted', 'dashed'], { toolbar: 'solid' });
  const h = r.lift('line-style', r.$('tb'));
  assert.equal(h.start(at(null)), true);
  assert.deepEqual(r.chips.map((c) => c.text), ['Solid']);
  assert.equal(glow(r.$('vp')), 'on');
  assert.equal(glow(r.$('sel-style')), 'on', 'the bar holds another style');
  assert.equal(glow(r.$('tb')), '', 'the source is never a target');
  h.move(at(r.$('vp')));
  assert.deepEqual(r.styles(), ['solid', 'solid']);
  h.move(at(r.$('elsewhere')));
  assert.deepEqual(r.styles(), ['dotted', 'dashed'], 'leaving puts every line back');
  h.move(at(r.$('vp')));
  h.drop(at(r.$('vp')));
  assert.deepEqual(r.styles(), ['solid', 'solid']);
  assert.equal(r.steps(), 1);
  assert.deepEqual(idle(r), { lit: 0, chips: 0, held: false });
});

test('the toolbar style onto the bar\'s Style: the selected line alone previews, the bar shows it, one step', (t) => {
  const r = rig(t, ['dotted', 'dashed'], { toolbar: 'solid', selected: 0 });
  const h = r.lift('line-style', r.$('tb'));
  h.start(at(null));
  h.move(at(r.$('sel-style')));
  assert.equal(glow(r.$('sel-style')), 'over');
  assert.equal(r.$('sel-style').value, 'solid');
  assert.deepEqual(r.styles(), ['solid', 'dashed']);
  h.move(at(r.$('elsewhere')));
  assert.equal(r.$('sel-style').value, 'dotted');
  assert.deepEqual(r.styles(), ['dotted', 'dashed']);
  h.move(at(r.$('sel-style')));
  h.drop(at(r.$('sel-style')));
  assert.deepEqual(r.styles(), ['solid', 'dashed']);
  assert.equal(r.steps(), 1);
  assert.deepEqual(idle(r), { lit: 0, chips: 0, held: false });
});

test('the bar\'s Style onto the toolbar\'s sets the default with no history step', (t) => {
  const r = rig(t, ['dotted', 'dashed'], { toolbar: 'solid' });
  const h = r.lift('sel-style');
  h.start(at(null));
  assert.equal(glow(r.$('tb')), 'on');
  h.move(at(r.$('tb')));
  assert.equal(r.$('line-style').value, 'dotted');
  h.drop(at(r.$('tb')));
  assert.equal(r.app.style, 'dotted');
  assert.equal(r.steps(), 0);
  assert.deepEqual(r.styles(), ['dotted', 'dashed']);
});

test('a target holding the value lights and takes nothing; with no line selected or read-only the bar is no target', (t) => {
  const r = rig(t, ['solid', 'solid'], { toolbar: 'solid' });
  const lifted = (x) => { const h = x.lift('line-style', x.$('tb')); h.start(at(null)); return h; };
  let changes = 0;
  r.$('sel-style').addEventListener('change', () => { changes += 1; });
  let h = lifted(r);
  assert.deepEqual([glow(r.$('vp')), glow(r.$('sel-style'))], ['on', 'on']);
  h.cancel();
  for (const target of [r.$('vp'), r.$('sel-style')]) {
    h = lifted(r);
    h.move(at(target));
    assert.deepEqual(r.styles(), ['solid', 'solid'], 'the hover preview shows no change');
    h.drop(at(target));
  }
  assert.deepEqual(r.styles(), ['solid', 'solid']);
  assert.equal(r.$('sel-style').value, 'solid');
  assert.equal(r.steps(), 0);
  assert.equal(changes, 0, 'no change event');
  assert.deepEqual(idle(r), { lit: 0, chips: 0, held: false });
  const none = rig(t, ['dotted'], { selected: -1 });
  h = lifted(none);
  assert.equal(glow(none.$('sel-style')), '');
  h.cancel();
  const ro = rig(t, ['dotted'], { readOnly: true });
  h = lifted(ro);
  assert.deepEqual([glow(ro.$('sel-style')), glow(ro.$('vp'))], ['', '']);
  h.cancel();
});

test('an open list lifts nothing; Escape and a drop elsewhere change nothing and leave nothing lit', (t) => {
  const r = rig(t, ['dotted', 'dashed']);
  r.$('tb').setAttribute('aria-expanded', 'true');
  assert.equal(r.lift('line-style', r.$('tb')).start(at(null)), false);
  r.$('tb').setAttribute('aria-expanded', 'false');
  for (const end of [(h) => h.cancel(), (h) => h.drop(at(r.$('elsewhere')))]) {
    const h = r.lift('line-style', r.$('tb'));
    h.start(at(null));
    h.move(at(r.$('vp')));
    end(h);
    assert.deepEqual(r.styles(), ['dotted', 'dashed']);
    assert.equal(r.steps(), 0);
    assert.deepEqual(idle(r), { lit: 0, chips: 0, held: false });
  }
});

test('a row lands on its own selector as its pick; the closed filter, already worn, lights the canvas and changes nothing', (t) => {
  const r = rig(t, ['dotted']);
  r.$('image-filter').value = 'none';
  const li = r.doc.createElement('li');
  let picks = 0;
  li.addEventListener('click', () => { picks += 1; });
  const h = selectRowHooks(r.app, r.$('sel-style'), li, 'dashed', { doc: r.doc });
  h.start(at(null));
  assert.equal(glow(r.$('vp')), 'on', 'a bar row restyles every line on the canvas');
  h.drop(at(r.$('sel-style')));
  assert.equal(picks, 1);
  assert.equal(litTargets(), 0);
  let filters = 0;
  r.$('image-filter').addEventListener('change', () => { filters += 1; });
  const f = r.lift('image-filter');
  f.start(at(null));
  assert.equal(glow(r.$('vp')), 'on');
  f.move(at(r.$('vp')));
  assert.equal(r.app.imageFilter, 'none', 'the hover preview shows no change');
  f.drop(at(r.$('vp')));
  assert.equal(r.app.imageFilter, 'none');
  assert.equal(filters, 0, 'no change event');
  assert.equal(typeof listDragOut(r.app, r.$('sel-style')), 'function', 'the bar\'s rows drag too');
});

test('a preview keeps the line still being drawn on screen, and puts back the very same one', (t) => {
  const r = rig(t, ['dotted']);
  const drawing = { points: structuredClone(pts), style: 'solid' };
  r.app.currentLine = drawing;
  const p = createDragPreview(r.app, PREVIEW.toolbarColor('style', { style: 'dashed' }));
  p.show();
  assert.notEqual(r.app.currentLine, null);
  p.hide();
  assert.equal(r.app.currentLine, drawing);
});
