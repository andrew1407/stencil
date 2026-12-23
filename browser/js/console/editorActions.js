import { startDrawingMode, stopDrawingMode } from '../core/draw/mode.js';
import { flipSelectedLine, rotateLineAt, rotateSelectedLineQuarter } from '../core/draw/transformOps.js';
import { cliModeGate } from './shell/gate.js';
import { assertEditable } from '../core/app/viewerLock.js';
// ── window.stencil's chainable editor actions ────────────────────────────────
// Transforms, the draw/voice toggles, viewport pan/zoom, and the bulk apply() that
// fans one object out over the settings namespace and these same members.
// Any angle, clockwise, about `at` in picture px (the centre when absent); lines turn along. Always one
// undo step on an open picture, so a script's @undo counts a tilt the edge stopped whole.
const tiltImage = (app, degrees, at) => {
  assertEditable(app);
  const deg = Number(degrees);
  if (!Number.isFinite(deg) || Math.abs(deg) > 360) throw new Error('tilt takes at most 360 degrees either way — e.g. stencil.tilt(7.5)');
  if (at != null && !(Number.isFinite(at.x) && Number.isFinite(at.y))) throw new Error('tilt pivot takes {x, y} in picture px — e.g. stencil.tilt(7.5, {x: 120, y: 80})');
  if (app.imageModel.turnImage(deg, at ?? null) === 0 && app.originalImage) app.saveHistory();
};

// Line `n` alone — 1 the first, -1 the last, as @rotate-line counts — about `at` in picture px, its own
// centre when absent, stopped at the picture's edge. The degrees applied.
export const rotateLineBy = (app, n, degrees, at) => {
  assertEditable(app);
  const line = Number(n), deg = Number(degrees), count = app.lines.length;
  if (!Number.isInteger(line) || line === 0) throw new Error('rotateLine counts lines from 1, or back from -1 — e.g. stencil.rotateLine(1, 30)');
  if (!Number.isFinite(deg) || Math.abs(deg) > 360) throw new Error('rotateLine takes at most 360 degrees either way — e.g. stencil.rotateLine(1, 30)');
  if (at != null && !(Number.isFinite(at.x) && Number.isFinite(at.y))) throw new Error('rotateLine pivot takes {x, y} in picture px — e.g. stencil.rotateLine(1, 30, {x: 120, y: 80})');
  if (Math.abs(line) > count) throw new Error(`there is no line ${line} — the picture has ${count}`);
  return rotateLineAt(app, line > 0 ? line - 1 : count + line, deg, at ?? null);
};

export const createEditorActions = ({ app }) => {
  let stencil;   // the frozen facade, handed over by setFacade after the guard

  const api = {
    // ── Editor actions (chainable) ──
    rotateLeft() { assertEditable(app); app.imageModel.rotateImage(-1); return stencil; },
    rotateRight() { assertEditable(app); app.imageModel.rotateImage(1); return stencil; },
    tilt(degrees, at) { tiltImage(app, degrees, at); return stencil; },
    rotateLine(n, degrees, at) { rotateLineBy(app, n, degrees, at); return stencil; },
    // Mirror the whole picture left↔right; the crop window and every line follow.
    flipImage() { assertEditable(app); app.imageModel.flipImage(); return stencil; },
    // The SELECTED line about its bbox centre: flip, or a quarter turn ±90. No selection is a no-op.
    flipH() { assertEditable(app); flipSelectedLine(app, true); return stencil; },
    flipV() { assertEditable(app); flipSelectedLine(app, false); return stencil; },
    rotate90() { assertEditable(app); rotateSelectedLineQuarter(app, 1); return stencil; },
    rotateMinus90() { assertEditable(app); rotateSelectedLineQuarter(app, -1); return stencil; },
    undo() { assertEditable(app); app.undo(); return stencil; },
    redo() { assertEditable(app); app.redo(); return stencil; },
    startDrawing() { cliModeGate('drawing'); assertEditable(app); startDrawingMode(app); return stencil; },
    stopDrawing() { stopDrawingMode(app); return stencil; },
    // Point-adding mode as a get/set toggle; enabling needs a loaded image, as the toolbar's guard does.
    get drawing() { return !!app.isDrawing; },
    set drawing(on) {
      if (on) { cliModeGate('drawing'); assertEditable(app); if (app.image && !app.isDrawing) startDrawingMode(app); }
      else if (app.isDrawing) stopDrawingMode(app);
    },
    // Hands-free voice chat (js/llm/voice/modes.js): listens with the chat closed and sends
    // every utterance as a turn. Turning it on stops any composer dictation.
    get voiceChat() { return !!app.voice?.voiceChat; },
    set voiceChat(on) {
      if (on) cliModeGate('voice chat');
      if (!app.voice) throw new Error('Voice input not ready — the editor UI has not wired yet');
      app.voice.voiceChat = !!on;
    },
    clearLines() { assertEditable(app); app.clearAllLines(); return stencil; },

    // Pan the canvas viewport by pixel deltas (positive x → right, y → down).
    move({ x = 0, y = 0 } = {}) {
      const vp = document.getElementById('canvas-viewport');
      if (vp) { vp.scrollLeft += Number(x) || 0; vp.scrollTop += Number(y) || 0; }
      return stencil;
    },

    // Zoom by a relative step (0.25 in, -0.4 out). With `point` ({x,y} in image px) the
    // zoom keeps that point fixed on screen; otherwise it recentres.
    zoom(amount, point) {
      const next = app.zoomPan.clampScale((app.scale || 1) + Number(amount || 0));
      if (point && (point.x != null || point.y != null)) app.zoomPan.zoomToImagePoint(next, Number(point.x) || 0, Number(point.y) || 0);
      else app.zoomPan.zoomAroundCenter(next);
      return stencil;
    },
    // Absolute zoom as a percentage (mirrors the toolbar's zoom % input).
    get zoomLevel() { return Math.round((app.scale || 1) * 100); },
    set zoomLevel(pct) { app.zoomPan.zoomAroundCenter(app.zoomPan.clampScale((Number(pct) || 100) / 100)); },
    // Fit the image to the window (the toolbar's "fit" button).
    zoomFit() { app.zoomPan.fitToWindow(); return stencil; },

    // The key list is the namespace's own — never Object.keys(opts), which would walk a
    // __proto__ payload in. A filter and its tint are one undo step.
    apply(opts = {}) {
      const set = stencil.settings;
      app.settings.filterStep(() => {
        for (const [k, d] of Object.entries(Object.getOwnPropertyDescriptors(set))) {
          if (typeof d.set === 'function' && opts[k] != null) set[k] = opts[k];
        }
      });
      if (opts.page != null) set.pageSize = opts.page;            // `page` alias for pageSize
      if (opts.showTooltip != null) app.settings.setTooltipOption('enabled', opts.showTooltip);
      if (opts.tooltip && typeof opts.tooltip === 'object')
        for (const k of ['enabled', 'page', 'screen', 'coords'])
          if (opts.tooltip[k] != null) app.settings.setTooltipOption(k, opts.tooltip[k]);
      if (opts.fullscreen != null) stencil.fullscreen = opts.fullscreen;
      if (opts.incognito != null) stencil.incognito = opts.incognito;
      if (opts.zoom != null) stencil.zoom(opts.zoom);
      if (opts.layout != null) stencil.layout = opts.layout;
      if (opts.crop && typeof opts.crop === 'object') stencil.crop(opts.crop);
      if (opts.move && typeof opts.move === 'object') stencil.move(opts.move);
      return stencil;
    },
  };

  return { api, setFacade: (f) => { stencil = f; } };
};
