// A colour dragged past the swatches (js/ui/drag/colorDrag.js over js/ui/drag/value/): a Lines-row
// swatch hovered shows the colour on itself and its line on the canvas, a row swatch lands on the
// canvas and on the titles (cross-kind), and every swatch whose colour changes the picture (the
// tint, the selected line's fill, the Blank fill) previews it while hovered and reverts on leaving.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { rig, ln, glow, snap } from '../../../helpers/valueDragRig.js';
import { colorDragHooks, swatchCanvas } from '../../../../js/ui/drag/colorDrag.js';
import { bindSwatchApp } from '../../../../js/ui/drag/colorDragSwatches.js';
import { titleTargets } from '../../../../js/ui/drag/value/titles.js';

const at = (target) => ({ x: 50, y: 50, target });
const colorRig = (t, lines, opts) => {
  const r = rig(t, lines, opts);
  bindSwatchApp(r.app);
  const swatch = (i, cls = 'lines-swatch') => r.doc.querySelector(`tr.lines-row[data-idx="${i}"]`).querySelector(`.${cls}`);
  const hooks = (el) => colorDragHooks(el, {
    chipFor: () => r.chip, canvas: swatchCanvas(r.app, el), extra: (c) => titleTargets(r.app, 'color', c, r.doc),
  });
  return { ...r, swatch, hooks };
};

test('the toolbar line colour over a row swatch: the swatch and its line show it, leaving reverts, a drop is one step', (t) => {
  const r = colorRig(t, [ln(2, 4, '#ff0000'), ln(2, 4, '#123456')]);
  const lines = r.app.lines;
  const target = r.swatch(1);
  const h = r.hooks(r.$('line-color'));
  h.start(at(null));
  assert.equal(glow(target), 'on');
  h.move(at(target));
  assert.equal(target.style.background, '#00ff00');
  assert.equal(r.app.lines[1].color, '#00ff00', 'the canvas repaints the line');
  assert.equal(lines[1].color, '#123456', 'on a copy');
  h.move(at(r.$('elsewhere')));
  assert.notEqual(target.style.background, '#00ff00');
  assert.equal(r.app.lines, lines);
  h.move(at(target));
  h.drop(at(target));
  assert.deepEqual(r.app.lines.map((l) => [l.color, l.pointColor]), [['#ff0000', ''], ['#00ff00', '#123456']]);
  assert.equal(r.steps(), 1);
});

test('a row swatch already that colour lights, previews no change, and its drop changes nothing', (t) => {
  const r = colorRig(t, [ln(2, 4, '#00ff00'), ln(2, 4, '#123456')]);
  const lines = r.app.lines;
  const before = snap(r.app);
  const target = r.swatch(0);
  const face = target.style.background;
  const h = r.hooks(r.$('line-color'));
  h.start(at(null));
  assert.deepEqual([glow(target), glow(r.swatch(1))], ['on', 'on']);
  h.move(at(target));
  assert.equal(glow(target), 'over');
  assert.equal(r.app.lines, lines, 'no preview copy');
  assert.equal(target.style.background, face, 'the swatch shows no change');
  h.drop(at(target));
  assert.equal(snap(r.app), before);
  assert.equal(r.app.selectedLineIdx, -1, 'the stroke swatch selects nothing');
  assert.equal(r.steps(), 0);
});

test('a row\'s line swatch onto the canvas: every line takes that row\'s colour as one step', (t) => {
  const r = colorRig(t, [ln(2, 4, '#ff0000'), ln(2, 4, '#123456', '#abcdef')]);
  const before = snap(r.app);
  const h = r.hooks(r.swatch(1));
  h.start(at(null));
  assert.equal(glow(r.$('vp')), 'on');
  h.move(at(r.$('vp')));
  assert.deepEqual(r.app.lines.map((l) => l.color), ['#123456', '#123456']);
  h.move(at(r.$('elsewhere')));
  assert.equal(snap(r.app), before);
  h.move(at(r.$('vp')));
  h.drop(at(r.$('vp')));
  assert.deepEqual(r.app.lines.map((l) => [l.color, l.pointColor]), [['#123456', '#ff0000'], ['#123456', '#abcdef']]);
  assert.equal(r.steps(), 1);
});

test('a row\'s point swatch onto the canvas sets every point colour', (t) => {
  const r = colorRig(t, [ln(2, 4, '#ff0000', '#abcdef'), ln(2, 4, '#123456')]);
  const h = r.hooks(r.swatch(0, 'lines-point-swatch'));
  h.start(at(null));
  h.drop(at(r.$('vp')));
  assert.deepEqual(r.app.lines.map((l) => l.pointColor), ['#abcdef', '#abcdef']);
  assert.deepEqual(r.app.lines.map((l) => l.color), ['#ff0000', '#123456']);
  assert.equal(r.steps(), 1);
});

test('a row\'s point swatch onto the "Line" title recolours every line; the toolbar point colour onto "Point" every point', (t) => {
  const r = colorRig(t, [ln(2, 4, '#ff0000', '#abcdef'), ln(2, 4, '#123456')]);
  let h = r.hooks(r.swatch(0, 'lines-point-swatch'));
  h.start(at(null));
  assert.equal(glow(r.title('line')), 'on');
  h.move(at(r.title('line')));
  assert.deepEqual(r.app.lines.map((l) => l.color), ['#abcdef', '#abcdef']);
  h.drop(at(r.title('line')));
  assert.deepEqual(r.app.lines.map((l) => [l.color, l.pointColor]), [['#abcdef', '#abcdef'], ['#abcdef', '#123456']]);
  assert.equal(r.steps(), 1);
  h = r.hooks(r.$('point-color'));
  h.start(at(null));
  h.drop(at(r.title('point')));
  assert.deepEqual(r.app.lines.map((l) => l.pointColor), ['#0000ff', '#0000ff']);
  assert.equal(r.steps(), 2);
});

test('a title every line already matches lights, and its hover and drop change nothing; Escape changes nothing', (t) => {
  const r = colorRig(t, [ln(2, 4, '#00ff00'), ln(2, 4, '#00ff00', '#abcdef')]);
  const before = snap(r.app);
  let h = r.hooks(r.$('line-color'));
  h.start(at(null));
  assert.deepEqual([glow(r.title('line')), glow(r.title('point'))], ['on', 'on']);
  h.move(at(r.title('line')));
  assert.equal(snap(r.app), before, 'the hover preview shows no change');
  h.drop(at(r.title('line')));
  assert.equal(snap(r.app), before);
  assert.equal(r.steps(), 0);
  h = r.hooks(r.$('line-color'));
  h.start(at(null));
  h.move(at(r.title('point')));
  h.cancel();
  assert.equal(snap(r.app), before);
  assert.equal(r.steps(), 0);
});

test('the tint field previews the tint while hovered (Tint on), and nothing while the filter is off', (t) => {
  for (const [filter, shows] of [['custom', true], ['none', false]]) {
    const r = colorRig(t, [ln(2, 4)]);
    r.doc.body.insertAdjacentHTML('beforeend', '<input type="color" id="filter-color" value="#7c3aed">');
    Object.assign(r.app, { imageFilter: filter, filterColor: '#7c3aed' });
    const h = r.hooks(r.$('line-color'));
    h.start(at(null));
    h.move(at(r.$('filter-color')));
    assert.equal(r.app.filterColor, shows ? '#00ff00' : '#7c3aed');
    assert.equal(r.$('filter-color').value, shows ? '#00ff00' : '#7c3aed');
    h.move(at(r.$('elsewhere')));
    assert.equal(r.app.filterColor, '#7c3aed');
    assert.equal(r.$('filter-color').value, '#7c3aed');
    h.cancel();
  }
});

test('the selected line\'s fill previews on its line, an unfilled area taking it solid', (t) => {
  const r = colorRig(t, [{ ...ln(2, 4), locked: true, fillColor: '' }], { selected: 0 });
  r.doc.body.insertAdjacentHTML('beforeend', '<div class="control-group"><input type="color" id="sel-fill" value="#ffffff"><input class="alpha-input" value="0"></div>');
  const h = r.hooks(r.$('line-color'));
  h.start(at(null));
  h.move(at(r.$('sel-fill')));
  assert.equal(r.app.lines[0].fillColor, '#00ff00');
  h.move(at(r.$('elsewhere')));
  assert.equal(r.app.lines[0].fillColor, '');
  h.cancel();
  assert.equal(r.steps(), 0);
});

test('the toolbar line colour over the Blank fill shows the blank in it, leaving reverts, a drop commits through the picker', async (t) => {
  const { wireBlankColorButton } = await import('../../../../js/ui/bindings/controls/blankColorButton.js');
  const r = colorRig(t, [ln(2, 4)]);
  r.doc.body.insertAdjacentHTML('beforeend', `<button id="blank-color-btn"><span class="blank-color-swatch"></span>Blank</button>
    <input id="blank-color-input" type="color" aria-hidden="true">`);
  const fills = [];
  Object.assign(r.app, { blankColor: '#000000', image: {} });
  r.app.renderer.previewFill = (c) => fills.push(c);
  wireBlankColorButton(r.app);
  const commits = [];
  r.$('blank-color-input').dispatchEvent = (e) => commits.push(`${e.type}:${r.$('blank-color-input').value}`);
  const btn = r.$('blank-color-btn');
  const h = r.hooks(r.$('line-color'));
  h.start(at(null));
  assert.equal(glow(btn), 'on');
  h.move(at(btn));
  assert.deepEqual(fills, ['#00ff00']);
  assert.equal(btn.querySelector('.blank-color-swatch').style.background, '#00ff00');
  h.move(at(r.$('elsewhere')));
  assert.deepEqual(fills, ['#00ff00', null]);
  h.move(at(btn));
  h.drop(at(btn));
  assert.deepEqual(commits, ['change:#00ff00']);
  r.app.blankColor = null;
});
