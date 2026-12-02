// The Lines tab's rows (js/ui/panel/lines/list.js): each line is its number, its name, its own line
// colour and thickness, its point colour and size, its point count, its eye and its bin, every cell
// named by a tooltip, with the selection marked through one Set; the newest line is the top row.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { installLinesTab, makeLinesApp } from '../../../helpers/linesTabRig.js';

const { body } = installLinesTab();
const { renderLinesList } = await import('../../../../js/ui/panel/lines/list.js');
const { default: constants } = await import('../../../../../common/config/constants.json', { with: { type: 'json' } });
const { thickMax, pointMax } = constants.LIMITS;

const rows = () => body.children;
const rowOf = (i) => rows().find((r) => r.dataset.idx === String(i));
const cellsOf = (i) => rowOf(i).children;
const order = () => rows().map((r) => Number(r.dataset.idx));

test('a row is its number, name, line colour, thickness, point colour, point size, count, eye and bin', () => {
  const app = makeLinesApp();
  app.lines[0].name = 'Roof ridge';
  app.lines[2].hidden = true;
  renderLinesList(app);
  const [index, name, lineCell, thick, pointCell, size, count, eye, bin] = cellsOf(0);
  assert.deepEqual(order(), [2, 1, 0], 'newest line on top, the first one at the bottom');
  assert.equal(cellsOf(0).length, 9);
  assert.equal(index.textContent, '1');
  assert.deepEqual([name.className, name.textContent], ['lines-name', 'Roof ridge']);
  assert.deepEqual([cellsOf(1)[1].textContent, cellsOf(1)[1].classList.contains('lines-name-unset')], ['Line 2', true]);
  assert.equal(eye.children[0].getAttribute('aria-label'), 'Hide line 1');
  assert.ok(!rowOf(0).classList.contains('lines-row-hidden'));
  assert.ok(rowOf(2).classList.contains('lines-row-hidden'), 'a hidden line keeps its row, dimmed');
  assert.ok(cellsOf(2)[7].children[0].classList.contains('lines-eye-off'));
  assert.equal(lineCell.children[0].className, 'lines-swatch');
  assert.deepEqual([lineCell.children[0].style.background, lineCell.children[0].style.borderColor], ['#ff0000', '#ff0000']);
  assert.deepEqual([thick.className, thick.dataset.prop, thick.textContent], ['lines-num', 'thickness', '3']);
  assert.equal(pointCell.children[0].className, 'lines-point-swatch');
  assert.equal(pointCell.children[0].style.background, '#ff0000', 'no point colour of its own: the line\'s');
  assert.deepEqual([size.dataset.prop, size.textContent], ['pointSize', '6']);
  assert.equal(count.textContent, '2');
  assert.equal(bin.children[0].getAttribute('aria-label'), 'Remove line 1');
  assert.equal(cellsOf(1)[4].children[0].style.background, '#00ff00', 'a point colour of its own');
  assert.equal(cellsOf(1)[2].children[0].style.background, '#FFFF00', 'a colourless line shows the default stroke');
});

test('every cell is named by a tooltip; the numbers say their range', () => {
  const app = makeLinesApp();
  renderLinesList(app);
  const titles = cellsOf(0).slice(0, 7).map((c) => c.dataset.title.split('\n')[0]);
  assert.deepEqual(titles, ['Line 1', 'Line name', 'Line color', 'Line thickness', 'Point color', 'Point size', 'Points']);
  assert.match(cellsOf(0)[3].dataset.title, new RegExp(`–${thickMax} px`));
  assert.match(cellsOf(0)[5].dataset.title, new RegExp(`–${pointMax} px`));
  assert.equal(cellsOf(0)[7].children[0].dataset.title, 'Hide line');
  assert.equal(cellsOf(0)[8].children[0].dataset.title, 'Remove line');
});

test('an area keeps a compact marker: its fill inside the swatch, or a hollow ring without one', () => {
  const app = makeLinesApp();
  app.lines[0] = { ...app.lines[0], locked: true, fillColor: '#00ffff80' };
  app.lines[1] = { ...app.lines[1], locked: true, fillColor: 'transparent' };
  delete app.lines[2].pointSize;
  renderLinesList(app);
  const swatch = (i) => cellsOf(i)[2].children[0].style;
  assert.deepEqual([swatch(0).background, swatch(0).borderColor], ['#00ffff80', '#ff0000']);
  assert.equal(swatch(1).background, 'transparent');
  assert.match(cellsOf(0)[2].dataset.title, /^Line color — an area/);
  assert.equal(cellsOf(2)[5].textContent, '4', 'a line with no size of its own shows the toolbar\'s');
});

test('the selection is marked through one Set; an empty list is one message across every column', () => {
  const app = makeLinesApp();
  renderLinesList(app);
  assert.deepEqual([0, 1, 2].map((i) => rowOf(i).classList.contains('lines-row-selected')), [true, false, true]);
  app.lines = [];
  renderLinesList(app);
  assert.equal(rows().length, 1);
  assert.deepEqual([rows()[0].children[0].className, rows()[0].children[0].colSpan], ['empty-message', 9]);
});

// A re-render keeps the rows whose line did not move and builds only the ones that did.
test('a re-render rebuilds only the rows whose line changed, and ends as a fresh render', () => {
  const app = makeLinesApp();
  renderLinesList(app);
  const before = [0, 1, 2].map(rowOf);
  app.lines[1].thickness = 9;
  renderLinesList(app);
  assert.equal(rowOf(0), before[0], 'an unchanged line keeps its row');
  assert.notEqual(rowOf(1), before[1], 'the changed line gets a new one');
  assert.equal(rowOf(2), before[2]);
  assert.deepEqual(order(), [2, 1, 0]);
  assert.equal(cellsOf(1)[3].textContent, '9');
  const seen = rows().map((r) => [r.className, r.children.map((c) => c.textContent)]);
  body.children.splice(0);
  renderLinesList(app);
  assert.deepEqual(rows().map((r) => [r.className, r.children.map((c) => c.textContent)]), seen, 'the same rows a fresh render builds');
});

test('a new line is a new row on top and the older rows keep theirs; removing it drops that top row', () => {
  const app = makeLinesApp();
  renderLinesList(app);
  const before = [...rows()];
  app.lines.push({ points: [{ x: 1, y: 1 }], color: '#123456', thickness: 2, pointSize: 4 });
  renderLinesList(app);
  assert.deepEqual(order(), [3, 2, 1, 0]);
  assert.deepEqual(rows().slice(1), before, 'the older lines keep their rows');
  app.lines.pop();
  renderLinesList(app);
  assert.deepEqual(rows(), before);
});
