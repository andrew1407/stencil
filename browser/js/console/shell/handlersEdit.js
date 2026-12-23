// The edit half of the console's commands, each a facade call: what brings a picture in, the
// transforms, the colours and the saves. A handler returns the lines to print (or nothing) and
// throws the error to show; the interpreter prints both.
import { guardedFetch } from '../../net/fetchGuard.js';
import { readJsonCapped } from '../../net/cappedBody.js';
import { normalizePageSize } from '../../core/settings/units.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
import { parseCropSpec, splitWords } from './grammar.js';
import { rotateLineBy } from '../editorActions.js';
import { PAGE_FIT_MODES, PAGE_ANCHORS, isPlaceFit } from '../../core/parse/pageFit.js';

const FILTERS = ['none', 'bw', 'sepia', 'invert', 'contour'];
const MAX_UNDO = 1000;

const needImage = (app) => { if (!app.image) throw new Error("no image loaded — '/upload', '/blank' or '/open' first"); };

const isFormat = (tok) => Object.keys(constants.PAGE_SIZES).some((n) => n.toLowerCase() === tok.toLowerCase());

// `blank [fmt] [w h] [color]`: a page format or an explicit pixel pair, never both, then a colour.
export const parseBlank = (arg) => {
  const words = splitWords(arg);
  const out = { format: null, width: null, height: null, color: '#ffffff' };
  let i = 0;
  if (words[i] && isFormat(words[i])) out.format = normalizePageSize(words[i++]);
  if (words[i] && /^\d+$/.test(words[i])) {
    if (out.format || !/^\d+$/.test(words[i + 1] ?? '')) return null;
    out.width = Number(words[i]); out.height = Number(words[i + 1]); i += 2;
  }
  if (words[i]) out.color = words[i++];
  return i === words.length ? out : null;
};

export const editHandlers = ({ app, stencil }) => ({
  async upload(arg, host) {
    if (!arg) { host.pickFile(); return; }
    await stencil.load(arg);
    return `loaded ${arg}`;
  },
  async blank(arg) {
    const b = parseBlank(arg);
    if (!b) throw new Error("blank takes '[format] [w h] [color]' — e.g. '/blank 800 600 white' or '/blank b5 pink'");
    if (b.format) stencil.pageSize = b.format;
    await stencil.blank(b.color, b.width ? { size: { width: b.width, height: b.height } } : {});
    return 'blank page ready';
  },
  format(arg) {
    const words = splitWords(arg);
    if (!words.length) return [`page format: ${stencil.pageSize}`, `formats: ${Object.keys(constants.PAGE_SIZES).join(' ')} custom <w> <h>`];
    if (words[0].toLowerCase() === 'custom') {
      const [w, h] = [Number(words[1]), Number(words[2])];
      if (!(w > 0 && h > 0)) throw new Error("custom takes '<w> <h>' in cm — e.g. '/format custom 20 15'");
      stencil.apply({ pageSize: 'custom', pageWidth: w, pageHeight: h });
      return `page format: custom ${w}×${h}cm`;
    }
    stencil.pageSize = words[0];
    return `page format: ${stencil.pageSize}`;
  },
  fit(arg) {
    const [mode, anchor, extra] = splitWords(arg);
    const pick = (list, w) => list.find((n) => n.toLowerCase() === String(w).toLowerCase());
    if (!mode) return [`page fit: ${stencil.pageFit}${isPlaceFit(stencil.pageFit) ? ` at ${stencil.pageAnchor}` : ''}`,
      `fits: ${PAGE_FIT_MODES.join(' ')}`, `anchors (place fits): ${PAGE_ANCHORS.join(' ')}`];
    const fit = pick(PAGE_FIT_MODES, mode);
    const at = anchor === undefined ? stencil.pageAnchor : pick(PAGE_ANCHORS, anchor);
    if (!fit || !at || extra !== undefined) throw new Error(`unknown page fit '${arg.trim()}' — type '/fit' to list the fits and anchors`);
    stencil.pageAnchor = at;
    stencil.pageFit = fit;
    return `page fit set to ${fit}${isPlaceFit(fit) ? ` at ${at}` : ''}`;
  },
  async apply(arg) {
    needImage(app);
    if (!arg) throw new Error("apply needs a layout: '/apply <url>' or '/apply {\"lines\":[…]}'");
    let json = arg;
    if (!arg.trimStart().startsWith('{')) {
      const resp = await guardedFetch(arg);
      if (!resp.ok) throw new Error(`could not fetch ${arg} (HTTP ${resp.status})`);
      try { json = await readJsonCapped(resp); } catch (e) { throw new Error(`${arg} is not a layout: ${e.message}`); }
    }
    stencil.applyLayout(json);
    return 'layout drawn';
  },
  crop(arg) {
    needImage(app);
    const spec = parseCropSpec(arg);
    if (!spec || !Object.keys(spec).some((k) => k !== 'landscape')) throw new Error('crop takes edges — e.g. "/crop x1=10% x2=90% y1=10% y2=90%" (units: px, cm, mm, in, %)');
    stencil.crop(spec);
    return 'cropped';
  },
  rotate(arg) {
    needImage(app);
    const n = Number(arg);
    if (!Number.isInteger(n)) throw new Error("rotate takes a whole number of quarter turns — e.g. '/rotate 1', '/rotate -1'");
    const turns = ((n % 4) + 4) % 4;
    if (turns === 0) return 'no change (a full turn)';
    if (turns === 3) stencil.rotateLeft(); else for (let i = 0; i < turns; i++) stencil.rotateRight();
    return `rotated ${n * 90}°`;
  },
  tilt(arg) {
    needImage(app);
    const words = String(arg ?? '').trim().split(/\s+/).filter(Boolean);
    const [deg, x, y, ...rest] = words.map(Number);
    const usage = "tilt takes degrees — e.g. '/tilt 7.5', '/tilt -30 120 80'";
    const hasPivot = x !== undefined;
    const isValid = words.length > 0 && Number.isFinite(deg) && Math.abs(deg) <= 360 && rest.length === 0
      && (!hasPivot || (Number.isFinite(x) && Number.isFinite(y)));
    if (!isValid) throw new Error(usage);
    const was = stencil.imageTurn?.degrees ?? 0;
    stencil.tilt(deg, hasPivot ? { x, y } : null);
    const turned = (stencil.imageTurn?.degrees ?? 0) - was;
    if (Math.abs(((turned - deg) % 360 + 540) % 360 - 180) < 1e-6) return `tilted ${deg}°`;
    return `tilted ${Math.round(turned * 100) / 100}° (stopped at the edge)`;
  },
  'rotate-line'(arg) {
    needImage(app);
    const words = String(arg ?? '').trim().split(/\s+/).filter(Boolean);
    const nums = words.map(Number);
    const [n, deg, x, y] = nums;
    const isValid = (words.length === 2 || words.length === 4) && nums.every(Number.isFinite)
      && Number.isInteger(n) && n !== 0 && Math.abs(deg) <= 360;
    if (!isValid) throw new Error("rotate-line takes a line and degrees — e.g. '/rotate-line 1 30', '/rotate-line -1 90 120 80'");
    const applied = rotateLineBy(app, n, deg, words.length === 4 ? { x, y } : null);
    if (Math.abs(applied - deg) < 1e-6) return `rotated line ${n} by ${deg}°`;
    return `rotated line ${n} by ${Math.round(applied * 100) / 100}° (stopped at the edge)`;
  },
  flip() { needImage(app); stencil.flipImage(); return 'flipped'; },
  filter(arg) {
    needImage(app);
    const mode = String(arg).trim().toLowerCase();
    if (!mode) return `filter: ${stencil.filter}${stencil.filter === 'custom' ? ` ${stencil.filterColor}` : ''}`;
    if (FILTERS.includes(mode)) { stencil.filter = mode; return `filter: ${mode}`; }
    stencil.apply({ filter: 'custom', filterColor: arg.trim() });
    return `filter: tint ${stencil.filterColor}`;
  },
  async script(arg) {
    if (!arg) throw new Error("script takes .stc directives — e.g. '/script @crop 10%; @filter bw'");
    await stencil.execScript(arg.split(';').map((s) => s.trim()).filter(Boolean).join('\n'));
    return 'script ran';
  },
  undo() { stencil.undo(); return 'undone'; },
  redo() { stencil.redo(); return 'redone'; },
  reset() {
    let n = 0;
    while (app.history?.canUndo?.() && n < MAX_UNDO) { stencil.undo(); n++; }
    return n ? `reset: ${n} edit${n === 1 ? '' : 's'} undone` : 'nothing to undo (at the original)';
  },
  color(arg) {
    if (!arg) return `line colour: ${stencil.lineColor}`;
    stencil.lineColor = arg.trim();
    return `line colour: ${stencil.lineColor}`;
  },
  'point-color': (arg) => {
    if (!arg) return `point colour: ${stencil.pointColor || '(follows the line colour)'}`;
    stencil.pointColor = arg.trim().toLowerCase() === 'clear' ? '' : arg.trim();
    return `point colour: ${stencil.pointColor || '(follows the line colour)'}`;
  },
  'project-color': (arg) => {
    if (!arg) return `project colour: ${stencil.projectColor || '(default)'}`;
    stencil.projectColor = arg.trim().toLowerCase() === 'clear' ? '' : arg.trim();
    return `project colour: ${stencil.projectColor || '(default)'}`;
  },
  async save(arg) {
    needImage(app);
    const path = String(arg ?? '').trim();
    if (!path) { await stencil.save(); return 'saved'; }
    if (/\.stencil$/i.test(path)) { await stencil.saveProjectFile(); return 'project file saved'; }
    stencil.downloadImage();
    return 'picture saved';
  },
  layout() { needImage(app); stencil.downloadLayout(); return 'layout saved'; },
});
