// The toolbar and panel controls as areas over the editor's change feed (core/app/changes.js):
// each area gates its own controls and follows only the channels its inputs move on, so an edit
// repaints what it touched. updateButtons() runs every area: boot, theme, restore, a new picture.
import { composeControlTitle } from '../../utils.js';
import { hotkeys } from '../../core/settings/hotkeys.js';
import { CHANGE, FLUSH } from '../../core/app/changes.js';
import { settleMark } from '../motion/surface/marks.js';
import { revealControls } from '../motion/control/revealControls.js';
import { arriveIdleCard, holdIdleCard, idleCardHeld } from '../motion/control/idleArrival.js';
import { updateStencilSyncUI } from '../../core/project/fileIO.js';
import { syncDrawToggleUI, syncDrawModeUI } from '../panel/drawToggleUI.js';
import { updateProjectTitle } from '../projects/window/projectTitle.js';
import { renderLinesList } from '../panel/lines/list.js';
import { hostOwns } from '../pair/guest/target.js';
import { HOST_OWNS } from '../../net/pair/links.js';
import { setZoomInputValue } from '../../utils/zoomOverlay.js';
import { viewerGates } from './viewerGate.js';
import { isPairAddress } from '../../core/connection/urlRules.js';

const NOTHING_TO_REMOVE = 'Open an image first — nothing to remove';
const followers = new Set();
// The gated controls' view-model: each area decides a control's `disabled` here and paints it on the control; a
// hotkey or a list asking whether a control is live reads the model, never the DOM. Undo and redo ship off.
const models = new WeakMap();
const modelOf = (app) => {
  if (!models.has(app)) models.set(app, new Map([['undo', true], ['redo', true]]));
  return models.get(app);
};
export const setGate = (app, id, off, doc = globalThis.document) => {
  modelOf(app).set(id, !!off);
  const el = doc?.getElementById?.(id);
  if (el) el.disabled = !!off;
};
// `fallback` answers for a control no area gates.
export const gateOff = (app, id, fallback = false) => {
  const model = app ? modelOf(app) : null;
  return model?.has(id) ? model.get(id) : !!fallback;
};

// `fn(names)` runs after every sweep or flush with the areas that ran, so a surface mirroring the
// editor (the open context menu) follows it.
export const onButtonsUpdated = (fn) => { followers.add(fn); return () => followers.delete(fn); };

const historyGates = (app) => {
  let undo = false, redo = false;
  if (!app.image || app.compareReadOnly()) [undo, redo] = [true, true];
  else if (app.isDrawing && app.currentLine) {
    undo = app.currentLine.points.length === 0;
    redo = !app.undonePoints || app.undonePoints.length === 0;
  } else [undo, redo] = [!app.history.canUndo(), !app.history.canRedo()];
  setGate(app, 'undo', undo);
  setGate(app, 'redo', redo);
};

const canvasGates = (app) => {
  const readOnly = app.compareReadOnly();
  // Fullscreen is not gated on an image: the empty editor still has the canvas and toolbar.
  setGate(app, 'fullscreen-toggle', false);
  const noImage = !app.image;
  // body.canvas-empty keeps fullscreen on the page ground; both classes drive the canvas
  // cursor (css/layout/canvas/cursor.css).
  const body = document.body;
  const wasAim = !!body && !body.classList.contains('canvas-empty') &&
    !body.classList.contains('canvas-readonly');
  body?.classList?.toggle('canvas-empty', noImage);
  body?.classList?.toggle('canvas-readonly', readOnly);
  // On a transition, drop the inline cursor a hover left behind; mid-drag cursors survive.
  if (app.canvas && wasAim !== (!noImage && !readOnly)) app.canvas.style.cursor = '';
  for (const id of ['zoom-in', 'zoom-out', 'zoom-fit', 'zoom-input']) setGate(app, id, noImage);
  if (noImage) setZoomInputValue(100);   // nothing to zoom: the box reads the plain 100% a new picture starts from
  // The blank-image creator lives on the empty canvas only and arrives when a picture leaves,
  // never on the first paint (display starts unset). Desktop twin: CanvasWidget::clearImage.
  const idleCreate = document.getElementById('idle-create-wrap');
  if (idleCreate) {
    const wasShown = idleCreate.style.display !== 'none';
    idleCreate.style.display = noImage ? '' : 'none';
    // A picture leaving holds it; that leave brings it in when the picture has gone (motion/control/canvasLeave.js).
    if (!noImage) holdIdleCard(false, idleCreate);
    else if (!wasShown && !idleCardHeld(idleCreate)) arriveIdleCard(idleCreate);
  }
};

// Start/Stop stays clickable while drawing — that is how you stop. Syncing the mode toggle
// records its current face, so the first Line↔Rect switch is a swap.
const drawGates = (app) => {
  const off = !app.image || app.compareReadOnly();
  setGate(app, 'draw-toggle', off);
  syncDrawToggleUI(app);
  setGate(app, 'draw-mode-toggle', off);
  syncDrawModeUI(app);
};

// The Image section swap is half sand: the leaving side goes at once, only the arriving
// side slides open under gathering motes (motion.js revealControls).
const swapShown = (el, show) => {
  if (!el) return;
  if (show) { revealControls(el, true); return; }
  settleMark(el);
  el.style.display = 'none';
};

// data-disabled-reason (in the markup) feeds the tooltip via composeControlTitle.
const imageGates = (app) => {
  const hasImage = !!app.image;
  for (const id of ['crop-image', 'flip-horizontal', 'rotate-left', 'rotate-right', 'compare-mode', 'save-image',
    'save-project-btn', 'upload-json-btn']) setGate(app, id, !hasImage);
  setGate(app, 'image-filter', false);   // a tint chosen ahead colours the next picture
  swapShown(document.getElementById('load-image-btn'), !hasImage);
  swapShown(document.getElementById('image-actions'), hasImage);
  for (const span of document.querySelectorAll(':is(stencil-toolbar, #fs-controls-panel) [data-needs-image]')) swapShown(span, hasImage);
  // "Open in…" hides entirely when no target is available (see openInAvailable).
  const openInBtn = document.getElementById('open-in-btn');
  if (openInBtn) openInBtn.style.display = (hasImage && app.openInAvailable()) ? '' : 'none';
  // Hidden for server projects: they are removed from the projects list only. Through a pairing the host removes
  // its own and a guest sees it greyed, saying the host does; an empty editor has nothing to clear (desktop parity).
  const clearBtn = document.getElementById('clear-storage');
  const guest = hostOwns(app);
  if (clearBtn) {
    clearBtn.style.display = app.remoteLink && !isPairAddress(app.remoteLink.address) ? 'none' : '';
    clearBtn.dataset.disabledReason = guest ? HOST_OWNS : NOTHING_TO_REMOVE;
  }
  setGate(app, 'clear-storage', !hasImage || guest);
};

// Description, keywords and links live in a saved project's meta, so the three gate together.
const projectGates = (app) => {
  updateStencilSyncUI(app);
  const hasProject = app.activeProjectId != null && !app.storage?.incognito;
  for (const id of ['description-btn', 'keywords-btn', 'links-btn']) setGate(app, id, !hasProject);
};

const projectFaces = (app) => {
  app.updateIncognitoUI();
  updateProjectTitle(app);
};

const linesGates = (app) => {
  const hasLines = app.lines?.length > 0;
  setGate(app, 'download-json', !hasLines);
  setGate(app, 'copy-json-btn', !hasLines);
  setGate(app, 'clear-all-lines', !hasLines || app.compareReadOnly());
};

// A new line's points list as they are drawn, as the desktop's panel line (CanvasWidget::panelLine): a selected
// line keeps the table, and an empty stroke leaves the line it listed (user report: no points showed while drawing).
const listStroke = (app) => {
  const stroke = app.isDrawing && app.continueLineIdx < 0 && app.selectedLineIdx < 0 ? app.currentLine : null;
  if (stroke && (stroke.points.length || app.coordLineIdx === -1)) app.coordTable?.update(stroke.points, -1);
};

// Recompose tooltips so the reason line appears/clears with the disabled state; an unchanged
// tip is not rewritten, so the page-wide attribute observer sees only real changes.
const recomposeTips = () => {
  document.querySelectorAll('[data-disabled-reason], [data-hk-title]').forEach(el => {
    const tip = composeControlTitle(el, hotkeys.isMac, id => hotkeys.get(id));
    if (el.dataset.tip !== tip) el.dataset.tip = tip;
  });
};

// In sweep order: every area's gates, one tooltip pass, then what each repaints after them.
export const AREAS = Object.freeze([
  { name: 'history', on: [CHANGE.history, CHANGE.drawing, CHANGE.compare], gate: historyGates },
  { name: 'canvas', on: [CHANGE.compare], gate: canvasGates },
  { name: 'draw', on: [CHANGE.drawing, CHANGE.compare], gate: drawGates },
  { name: 'image', on: [CHANGE.project], gate: imageGates },
  { name: 'project', on: [CHANGE.project, CHANGE.lines], gate: projectGates, after: projectFaces },
  { name: 'lines', on: [CHANGE.lines, CHANGE.compare], gate: linesGates },
  { name: 'list', on: [CHANGE.lines, CHANGE.selection], after: renderLinesList },
  { name: 'stroke', on: [CHANGE.history, CHANGE.drawing], after: listStroke },
  // Last, over every channel the others gate on: a viewer guest's lock wins over each control's own gate.
  { name: 'viewer', on: [CHANGE.history, CHANGE.drawing, CHANGE.compare, CHANGE.project, CHANGE.lines],
    gate: (app) => viewerGates(app, () => updateButtons(app), undefined, (id, off) => setGate(app, id, off)) },
]);

const runAreas = (app, areas) => {
  if (!areas.length) return;
  let gated = false;
  for (const area of areas) if (area.gate) { area.gate(app); gated = true; }
  if (gated) recomposeTips();
  for (const area of areas) area.after?.(app);
  const names = areas.map((area) => area.name);
  for (const fn of [...followers]) fn(names);
};

export function updateButtons(app) { runAreas(app, AREAS); }

// The card stays down while `work` brings a picture in (a skin's scene), so the frames before
// it lands never show it; released either way. Desktop: one repaint, nothing to hold.
export const whileIdleHeld = async (work, doc = document) => {
  const wrap = doc.getElementById?.('idle-create-wrap');
  holdIdleCard(true, wrap);
  try { return await work(); } finally { holdIdleCard(false, wrap); }
};

// Each area marks itself dirty on its channels; a FLUSH runs the dirty ones once, in sweep order.
export const wireControlState = (app) => {
  const dirty = new Set();
  const offs = AREAS.flatMap((area) => area.on.map((ch) => app.changes.on(ch, () => dirty.add(area))));
  offs.push(app.changes.on(FLUSH, () => {
    const due = AREAS.filter((area) => dirty.has(area));
    dirty.clear();
    runAreas(app, due);
  }));
  return () => offs.forEach((off) => off());
};
