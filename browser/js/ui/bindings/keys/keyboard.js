import { matchHotkey, isTypingTarget, hasTextSelection } from '../../../utils.js';
import HOTKEY_DEFS from '../../../../../common/config/hotkeysConfig.json' with { type: 'json' };
import { hotkeys } from '../../../core/settings/hotkeys.js';
import { hotkeyActions } from './hotkeyActions.js';
import { typingHotkeyId } from './hotkeyRules.js';
import { noteKeyGesture } from '../../canvas/gesturePoint.js';
import { selectedIndices } from '../../../core/line/selection.js';
import { dragMove } from '../../../core/touch/dragGestures.js';
import { removeSelectedLines } from '../../../core/line/editOps.js';
import { CHANGE, changed } from '../../../core/app/changes.js';
import { cliModeOn } from '../../../console/shell/gate.js';
import { ZOOM_PRESS_STEP, ZOOM_PRESS_STEP_BIG } from '../../../core/zoom/pan.js';
import { refusesEdit } from '../../../core/app/viewerLock.js';
import { pressWaits } from './coordLatch.js';
import { editorCovered } from '../../modal/registry.js';
export function wireKeyboard(app) {
  const { HK_HANDLERS, EDIT_HOTKEYS, LINE_TRANSFORM_HOTKEYS } = hotkeyActions(app);
  document.addEventListener('keydown', e => {
    if (cliModeOn()) return;   // the stage's prompt owns every key, the typing chords too
    if (isTypingTarget(e.target)) {
      const id = typingHotkeyId(e, hotkeys);
      if (id) {
        e.preventDefault();
        noteKeyGesture(id);
        HK_HANDLERS[id]?.();
      }
      return;
    }
    // Modifier-free only, so Alt+Delete keeps its own binding and Ctrl/Cmd+Shift+Backspace still
    // deletes the project file.
    if ((e.key === 'Delete' || e.key === 'Backspace') && !editorCovered(e.target) &&
        !e.altKey && !e.ctrlKey && !e.metaKey && !e.shiftKey &&
        !app.isDrawing && !app.compareReadOnly() && selectedIndices(app).length) {
      e.preventDefault();
      removeSelectedLines(app);
      return;
    }
    for (const def of HOTKEY_DEFS) {
      const combo = hotkeys.get(def.id);
      if (!combo) continue;
      if (!matchHotkey(e, combo)) continue;
      // Route the shared chord by selection: yield big-zoom to the flip binding (later in the
      // registry) when a line is selected, fall through when none is.
      if ((def.id === 'zoomInBig' || def.id === 'zoomOutBig') && selectedIndices(app).length >= 1 && !app.compareReadOnly()) continue;
      if (LINE_TRANSFORM_HOTKEYS.has(def.id) && selectedIndices(app).length === 0) continue;
      // Skip 'paste' here — let the browser fire its native paste event
      if (def.id === 'paste') return;
      // Compare view is read-only — swallow editing shortcuts (but keep view/nav ones); a viewer is told why.
      if (EDIT_HOTKEYS.has(def.id) && editorCovered(e.target)) return;
      if (EDIT_HOTKEYS.has(def.id) && refusesEdit(app)) { e.preventDefault(); return; }
      // With text selected, let the native Ctrl+C variants copy that text instead of hijacking them
      // for copy-image / copy-layout.
      if (['copyImage', 'copyImageOriginal', 'copyImageTint', 'copyLayout'].includes(def.id)
          && hasTextSelection()) return;
      e.preventDefault();
      noteKeyGesture(def.id);   // a confirm it raises grows from this hotkey's icon (gesturePoint.js)
      const fn = HK_HANDLERS[def.id];
      if (fn) fn(e);
      return;
    }

    // Alt + (=/+/−) ergonomic zoom shortcuts (not in the registry so they can't be remapped away)
    // Shift held → the big press step, otherwise the press step (core/state/zoomPan.hpp)
    if (e.altKey && !e.ctrlKey && !e.metaKey) {
      const inc = e.code === 'Equal' || e.code === 'NumpadAdd';
      const dec = e.code === 'Minus' || e.code === 'NumpadSubtract';
      if (inc || dec) {
        e.preventDefault();
        app.zoomPan.stepZoom(inc ? +1 : -1, e.shiftKey ? ZOOM_PRESS_STEP_BIG : ZOOM_PRESS_STEP);
      }
    }
  });

  // Refresh tooltip and cursor the instant a modifier is pressed or released over the canvas, so
  // the Shift and Ctrl tooltips update without re-hovering.
  const onModifierChange = e => {
    if (e.key !== 'Shift' && e.key !== 'Control' && e.key !== 'Alt' && e.key !== 'Meta') return;
    const mods = { ctrlKey: e.ctrlKey, shiftKey: e.shiftKey, altKey: e.altKey, metaKey: e.metaKey };
    app.tooltip.refresh(mods, !pressWaits(e, app.tooltip.coordLatch));
    // Live-switch an active segment/line drag the instant Shift is pressed or
    // released, even if the mouse is held still.
    if ((app.isDraggingSegment && app.draggingSegment) ||
        (app.isDraggingLine && app.draggingLine)) {
      dragMove(app, app.lastMouseClientX, app.lastMouseClientY, mods.shiftKey);
    }
    if (app.mouseOverCanvas && !app.isZoomRectDragging && !app.isPanning &&
      !app.isDraggingPoint && !app.isDraggingSegment && !app.isDraggingLine) {
      if (mods.altKey)                         app.canvas.style.cursor = 'grab';
      else if ((mods.ctrlKey || mods.metaKey) && !mods.shiftKey) app.canvas.style.cursor = 'copy';
      else if (mods.shiftKey)                  app.canvas.style.cursor = 'zoom-in';
      else app.canvas.style.cursor = !app.isDrawing && app.hoverLineIdx !== -1 ? 'pointer' : 'crosshair';
    }
  };
  document.addEventListener('keydown', onModifierChange);
  document.addEventListener('keyup', onModifierChange);

  // Physical KeyO (e.code) so it is layout-independent — Mac Option+key produces special e.key
  // chars. Not registry-driven because it needs key-up.
  const setHoldOriginal = on => {
    if (app.compareHoldOriginal === on) return;
    app.compareHoldOriginal = on;
    app.renderer.redraw();
    changed(app, CHANGE.compare);   // read-only peek greys the editing controls too
  };
  document.addEventListener('keydown', e => {
    if (e.repeat || isTypingTarget(e.target)) return;
    if (e.code === 'KeyO' && e.altKey && e.shiftKey && !e.ctrlKey && !e.metaKey && app.image) {
      e.preventDefault();
      setHoldOriginal(true);
    }
  });
  document.addEventListener('keyup', e => {
    // Releasing the letter OR any required modifier ends the peek.
    if (app.compareHoldOriginal &&
        (e.code === 'KeyO' || e.key === 'Alt' || e.key === 'Shift' || e.key === 'Meta' || e.key === 'Control'))
      setHoldOriginal(false);
  });
  // A lost focus (window blur / tab switch) never delivers key-up — drop the peek.
  window.addEventListener('blur', () => setHoldOriginal(false));
}
