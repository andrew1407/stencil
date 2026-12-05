// A viewer guest (contract §6b) on its host's project: every control that would change the project
// greys, its tip saying why, and comes back as it was once the lock lifts. The host refuses such
// writes anyway; this keeps the editor from offering them. Desktop twin: app/pair/PairTarget.cpp lockForViewer.
import { VIEW_ONLY, viewerLocked } from '../../core/app/viewerLock.js';

// What changes the picture, its lines or the project's own fields; viewing, zoom and copies stay live.
const LOCKED = Object.freeze(['undo', 'redo', 'draw-toggle', 'draw-mode-toggle', 'clear-all-lines', 'crop-image',
  'flip-horizontal', 'rotate-left', 'rotate-right', 'image-filter', 'filter-color', 'blank-color-btn',
  'upload-json-btn', 'script-btn', 'description-btn', 'keywords-btn', 'links-btn', 'project-name-edit',
  'project-color-btn', 'page-size', 'page-fit', 'page-anchor', 'custom-page-width', 'custom-page-height', 'allow-formulas', 'formula-x', 'formula-y']);

let locked = false;

// `resweep` runs every area again once the lock lifts, so each control's own gate decides it; `setOff` writes a
// control's state (the sweep's view-model, state.js setGate).
const paint = (el, off) => { el.disabled = off; };
export const viewerGates = (app, resweep, doc = globalThis.document, setOff = null) => {
  const write = (id, el, off) => (setOff ? setOff(id, off) : paint(el, off));
  const on = viewerLocked(app);
  if (!on && !locked) return;
  for (const id of LOCKED) {
    const el = doc?.getElementById?.(id);
    if (!el) continue;
    if (on) {
      if (el.dataset.viewerReason === undefined) el.dataset.viewerReason = el.dataset.disabledReason ?? '';
      el.dataset.disabledReason = VIEW_ONLY;
      write(id, el, true);
    } else if (el.dataset.viewerReason !== undefined) {
      if (el.dataset.viewerReason) el.dataset.disabledReason = el.dataset.viewerReason;
      else delete el.dataset.disabledReason;
      delete el.dataset.viewerReason;
      write(id, el, false);
    }
  }
  const lifted = locked && !on;
  locked = on;
  if (lifted) queueMicrotask(resweep);
};
