// The page a value drag test runs on (js/ui/drag/value/): the toolbar's number fields and swatches,
// the selected-line bar, and the Lines table with its titles and two rows, over a fake editor whose
// history records each committed edit.
import { installMenuDom } from './menuDom.js';
import { HistoryStack } from '../../js/core/historyStack.js';
import { TARGET_CLASS, TARGET_OVER_CLASS } from '../../js/ui/drag/iconDrag.js';

const pts = [{ x: 1, y: 1 }, { x: 5, y: 5 }];
export const ln = (thickness, pointSize, color = '#ff0000', pointColor = '') =>
  ({ points: structuredClone(pts), color, pointColor, thickness, pointSize });

const row = (i, l) => `<tr class="lines-row" data-idx="${i}">
  <td class="lines-swatch-cell"><span class="lines-swatch"></span></td><td class="lines-num" data-prop="thickness">${l.thickness}</td>
  <td class="lines-swatch-cell"><span class="lines-point-swatch"></span></td><td class="lines-num" data-prop="pointSize">${l.pointSize}</td></tr>`;

export const rig = (t, lines, { thickness = 2, pointSize = 4, readOnly = false, selected = -1 } = {}) => {
  const doc = installMenuDom();
  t.after(() => doc.restore());
  doc.body.innerHTML = `<input type="number" id="line-thickness" value="${thickness}"><input type="number" id="point-size" value="${pointSize}">
    <input type="color" id="line-color" value="#00ff00"><input type="color" id="point-color" value="#0000ff">
    <div id="vp"></div><span id="elsewhere"></span>
    <table id="lines-list"><thead><tr><th data-col="line">Line</th><th data-col="point">Point</th></tr></thead>
    <tbody>${lines.map((l, i) => row(i, l)).join('')}</tbody></table>`;
  const $ = (id) => doc.getElementById(id);
  const history = new HistoryStack();
  const app = {
    lines, thickness, pointSize, color: '#00ff00', pointColor: '#0000ff', history, selectedLineIdx: selected,
    selectedLines: [], currentLine: null, canvas: { closest: () => $('vp') }, compareReadOnly: () => readOnly,
    saveHistory: () => history.push({ lines: structuredClone(app.lines) }), panels: 0,
    showSelectionPanel() { app.panels += 1; }, settings: { preview: (k, v) => { app[k] = v; } },
    coordTable: { update() {} }, renderer: { redraw() {} }, zoomPan: { viewAnchor: () => null },
  };
  const sets = [];
  for (const [id, key] of [['line-thickness', 'thickness'], ['point-size', 'pointSize']])
    $(id).addEventListener('change', () => { app[key] = Number($(id).value); sets.push(`${key}:${$(id).value}`); });
  const cell = (i, prop) => doc.querySelector(`tr.lines-row[data-idx="${i}"]`).querySelector(`td[data-prop="${prop}"]`);
  const title = (col) => doc.querySelector(`th[data-col="${col}"]`);
  const chip = { move() {}, destroy() { chip.gone = true; } };
  return { doc, $, app, sets, cell, title, chip, steps: () => history.history.length };
};

export const glow = (el) => (el.classList.contains(TARGET_OVER_CLASS) ? 'over' : el.classList.contains(TARGET_CLASS) ? 'on' : '');
export const snap = (app) => JSON.stringify(app.lines);
export const sizes = (app, prop) => app.lines.map((l) => l[prop]);
