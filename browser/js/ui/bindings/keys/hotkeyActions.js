import { isSplitCompare } from '../../../utils.js';
import { setChecked } from '../../control/swap.js';
import { COMPARE_MODES } from '../../../core/settings/controller.js';
import { contextMenuPoint } from './hotkeyRules.js';
import { toggleDrawing } from '../../../core/draw/mode.js';
import { selectedIndices } from '../../../core/line/selection.js';
import { flipSelectedLine, rotateSelectedLineQuarter } from '../../../core/draw/transformOps.js';
import { removePoint, removeSelectedLines } from '../../../core/line/editOps.js';
import { canvasMouseMove } from '../../../core/pointer/hoverController.js';
import { confirmCloseProject } from '../../projects/closeProject.js';
import { WINDOWS } from '../../../console/api/windowsApi.js';
import { gateOff } from '../../control/state.js';
import { dropSelectionOnEscape } from './escapeFirst.js';
import { revealAwayChat } from '../../fullscreen/zones.js';
// No control was pressed: the top menu's editor falls from above the top centre and rises back up (modal/shell.js `from` null).
const openToolbarLook = () => document.querySelector('stencil-toolbar-look-modal')?.toggle(null);
// Every hotkey id the editor answers to, as one table of actions — plus the two sets
// the dispatcher consults: which are edits (inert while comparing) and which act on
// the selection. The keydown loop above is the only caller.
export function hotkeyActions(app, zoomKeys = null) {
  const clickIfActive = id => {
    const el = document.getElementById(id);
    if (!el || gateOff(app, id, el.disabled)) return;
    // Alt+<letter> presses Alt first, and Alt over an icon opens its window as a hover-peek
    // (ui/tip/popover.js); without claiming the peek the letter would toggle it straight back shut.
    if (el.__stencilGestures?.hotkey?.()) return;
    el.click();
  };
  // One step along the filters and the tint, wrapping (dir -1 = back). Through setImageFilter, so a
  // step is one undo step, marks the filter dirty and syncs to the server, as a toolbar pick does.
  const stepFilter = (dir) => {
    const opts = ['none', 'bw', 'sepia', 'invert', 'contour', 'custom'];
    const cur = opts.indexOf(app.imageFilter);
    app.settings.setImageFilter(opts[(cur + dir + opts.length) % opts.length]);
  };
  // Marks shown or hidden under a still pointer: hover again where it rests, under the keys held, so
  // no ring, row tint or cursor outlives a hidden mark (ui/bindings/canvasPointer.js does so on scroll).
  const hoverAgain = (e) => {
    if (!app.mouseOverCanvas || !e) return;
    canvasMouseMove(app, { clientX: app.lastMouseClientX, clientY: app.lastMouseClientY, timeStamp: e.timeStamp,
      altKey: e.altKey, shiftKey: e.shiftKey, ctrlKey: e.ctrlKey, metaKey: e.metaKey });
  };
  // The Points / Lines checkbox flipped as a click would, the marks redrawn and hovered again.
  const toggleShown = (id, key, e) => {
    const cb = document.getElementById(id);
    setChecked(cb, !cb.checked);
    app[key] = cb.checked;
    app.renderer.redraw();
    hoverAgain(e);
  };
  // Keyboard shortcuts — dispatched via the hotkeys registry
  const HK_HANDLERS = {
    // A window's hotkey presses its opener (common/config/uiStrings.json `windows`).
    ...Object.fromEntries(WINDOWS.filter((w) => typeof w.opener === 'string').map((w) => [w.hotkey, () => clickIfActive(w.opener)])),
    undo: () => { if (!gateOff(app, 'undo')) app.undo(); },
    redo: () => { if (!gateOff(app, 'redo')) app.redo(); },
    startDraw: () => toggleDrawing(app),
    togglePoints: (e) => toggleShown('show-points', 'showPoints', e),
    toggleLines: (e) => toggleShown('show-lines', 'showLines', e),
    cycleFilter: () => stepFilter(1),
    cycleFilterPrev: () => stepFilter(-1),
    cycleCompare: () => {
      if (!app.image) return;
      const cur = COMPARE_MODES.indexOf(app.compareMode);
      app.settings.setCompareMode(COMPARE_MODES[(cur + 1) % COMPARE_MODES.length]);
    },
    resetZoom: () => app.zoomPan.zoomToFit(), openToolbarLook,
    toggleControls: () => { const b = document.getElementById('toggle-controls');   if (b) b.click(); },
    togglePointsList: () => { const b = document.getElementById('toggle-coord-panel'); if (b) b.click(); },
    fullscreen: () => app.toggleFullscreen?.('screen'), fullscreenWindow: () => app.toggleFullscreen?.('window'),
    zoomIn: (e) => zoomKeys?.key(e, +1),
    zoomOut: (e) => zoomKeys?.key(e, -1),
    zoomInBig: (e) => zoomKeys?.key(e, +1, true),
    zoomOutBig: (e) => zoomKeys?.key(e, -1, true),
    // With a line selected Alt+R arms the line-rotate chord (Alt+R+←/→, wireArrowPan), so it must
    // not also spin the image. Alt+Shift+R is unaffected by the chord.
    rotateImageLeft: () => { if (app.image && selectedIndices(app).length === 0) app.imageModel.rotateImage(-1); },
    rotateImageRight: () => { if (app.image) app.imageModel.rotateImage(1); },
    flipImageHorizontal: () => { if (app.image) app.imageModel.flipImage(); },
    // Alt+Shift+Arrow transforms of the SELECTED line — flip about / rotate ±90 around its bbox
    // centre (same pivot as the arbitrary-angle rotate). The methods no-op without a selection.
    flipLineHorizontal: () => flipSelectedLine(app, true),
    flipLineVertical: () => flipSelectedLine(app, false),
    rotateLineCW90: () => rotateSelectedLineQuarter(app, 1),
    rotateLineCCW90: () => rotateSelectedLineQuarter(app, -1),
    // Ctrl+C's slot is 'split' while a split compare view is active, else 'current'. Resolved HERE,
    // not in copyImageToClipboard: the write must run synchronously inside this gesture.
    copyImage: () => app.export.copyImageToClipboard(isSplitCompare(app) ? 'split' : 'current'),
    copyImageOriginal: () => app.export.copyImageToClipboard('original'),
    copyImageTint: () => app.export.copyImageToClipboard('tint'),
    copyLayout: () => app.export.copyLayoutToClipboard(),
    // paste is handled by the native 'paste' event listener below — entry here is for hotkey display only
    paste: () => { /* handled by paste event */ },
    clearAllLines: () => app.clearAllLines(),
    // Deletes the WHOLE selection (selectedIndices() falls back to [selectedLineIdx]); with a
    // POINT focused the chord narrows to that point.
    deleteLine: () => {
      if (app.isDrawing) return;
      if (app.coordLineIdx >= 0 && app.focusedPtIdx >= 0) {
        removePoint(app, app.coordLineIdx, app.focusedPtIdx);
        return;
      }
      removeSelectedLines(app);
    },
    // Delete the focused point of the selected line (the point, not the whole line).
    deletePoint: () => {
      if (app.isDrawing) return;
      if (app.coordLineIdx >= 0 && app.focusedPtIdx >= 0) removePoint(app, app.coordLineIdx, app.focusedPtIdx);
    },
    // An open modal owns Escape first: it closes on this very keypress, so also dropping the canvas
    // selection behind it would be an invisible side effect of closing a dialog.
    deselect: (e) => { if (!document.querySelector('.modal-open') && !dropSelectionOnEscape(app, e)) app.deselectLine(); },
    // Toolbar/menu openers — each just drives the matching button so the shortcut and the
    // click path stay identical (clickIfActive skips a disabled control, like the UI does).
    loadImage: () => clickIfActive(app.image ? 'open-image-btn' : 'load-image-btn'),
    openAnotherImage: () => clickIfActive(app.image ? 'open-image-btn' : 'load-image-btn'),
    saveImage: () => clickIfActive('save-image'),
    saveImageOriginal: () => app.export.saveImage('original'),
    saveImageTint: () => app.export.saveImage('tint'),
    // Only rendered where the Web Share API takes files (mobile/PWA); exportService
    // guards the unsupported case with a toast, so the chord is safe everywhere.
    shareImage: () => clickIfActive('share-image'),
    downloadJson: () => clickIfActive('download-json'),
    uploadJson: () => clickIfActive('upload-json-btn'),
    saveProject: () => clickIfActive('save-project-btn'),
    openProject: () => clickIfActive('open-project-btn'),
    toggleLiveSync: () => clickIfActive('live-sync-btn'),
    deleteProject: () => clickIfActive('delete-project-btn'),
    // Remove the CURRENT project from the editor (the trash in Data) — distinct from
    // deleteProject above, which deletes the .stencil file on disk.
    clearProject: () => clickIfActive('clear-storage'),
    // Closes it here and keeps it saved; with nothing open it only says so.
    closeProject: () => confirmCloseProject(app),
    // The ✎ next to the project name: enters inline rename (focus + select). A no-op
    // with no saved project, exactly as clicking the pencil is.
    renameProject: () => clickIfActive('project-name-edit'),
    toggleTheme: () => clickIfActive('theme-toggle'),
    toggleIncognito: () => clickIfActive('incognito-toggle'),
    // An unpinned fullscreen chat away at its edge is open but inert: the press brings it in and focuses the composer.
    toggleChat: () => { if (!revealAwayChat()) clickIfActive('chat-btn'); },
    toggleVoiceChat: () => clickIfActive('voice-chat-btn'),
    // Shift+F10 raises a REAL contextmenu event on the viewport, so the right-click path
    // (contextMenu.js) stays the only path.
    contextMenu: () => {
      const viewport = document.getElementById('canvas-viewport');
      if (!viewport || document.getElementById('ctx-menu')?.classList.contains('ctx-open')) return;
      const { x, y } = contextMenuPoint(app, viewport.getBoundingClientRect());
      viewport.dispatchEvent(new MouseEvent('contextmenu', { clientX: x, clientY: y, bubbles: true, cancelable: true }));
    }
  };
  // Editing hotkeys are inert while a compare view is active (it's read-only).
  const EDIT_HOTKEYS = new Set([
    'startDraw', 'undo', 'redo', 'clearAllLines', 'deleteLine', 'deletePoint',
    'flipLineHorizontal', 'flipLineVertical', 'rotateLineCW90', 'rotateLineCCW90',
  ]);
  // The Alt+Shift+Arrow line transforms — flip ↑/↓, rotate ±90 ↔ — act on the selection only.
  // ↑/↓ share their combo with big-zoom, so the loop routes the shared chord by selection below.
  const LINE_TRANSFORM_HOTKEYS = new Set(['flipLineHorizontal', 'flipLineVertical', 'rotateLineCW90', 'rotateLineCCW90']);
  return { HK_HANDLERS, EDIT_HOTKEYS, LINE_TRANSFORM_HOTKEYS };
}
