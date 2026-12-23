// The defaults a double-click (dblReset.js, beside it) or a logo drop (drag/logoTargets.js) returns a control to:
// the DEFAULTS table by control id, read when the reset lands so a window rendered later still finds its
// own, and the menu rows that mirror a toolbar check (MIRRORS). Desktop twin: support/control/dblReset.hpp.
import { createEditorState } from '../../../core/editorState.js';
import { DEFAULT_PERIOD } from '../../../core/project/meta/projectPeriods.js';
import { defaultSettings as llmDefaults } from '../../../llm/settings.js';
import { DEFAULT_CONSOLE_SPEED, DEFAULT_MOTION_SPEED, DEFAULT_MULTI_WINDOW, DEFAULT_HOVER_PREVIEW } from '../../motion/motionPrefs.js';
import { defaultMotionMode, defaultDrawing, defaultThemeMode } from '../../skin/defaults.js';
import { DEFAULT_SORT_MODE } from '../../projects/window/projectSort.js';
import { SILENCE_MS_DEFAULT } from '../../../llm/voice/settings.js';
import { DEFAULT_NOTIFY_CHANNEL } from '../../../core/settings/notifyChannel.js';
import constants from '../../../../../common/config/constants.json' with { type: 'json' };

// The controls whose default the markup cannot say: read when the double-click lands, so a
// window rendered later still finds its own.
const editor = (key) => () => createEditorState()[key];
// A line's own colours reset to the ones a new line would take: the toolbar pickers'. The toolbar's
// point colour itself takes the toolbar's line colour; an area's fill the Visuals row's.
const fieldOr = (id, key) => (el) => el.ownerDocument?.getElementById(id)?.value || createEditorState()[key];
const toolbarColor = fieldOr('line-color', 'color');
export const DEFAULTS = Object.freeze({
  'page-size': editor('pageSize'), 'page-fit': editor('pageFit'), 'page-anchor': editor('pageAnchor'), 'unit-select': editor('unit'), 'image-filter': editor('imageFilter'),
  'line-style': editor('style'), 'compare-mode': editor('compareMode'), 'show-points': editor('showPoints'),
  'show-lines': editor('showLines'), 'allow-formulas': editor('allowFormulas'),
  'vs-appearance': (el) => defaultThemeMode(el.ownerDocument), 'vs-style': editor('style'), 'vs-motion-mode': (el) => defaultMotionMode(el.ownerDocument),
  'vs-draw-anim': (el) => defaultDrawing(el.ownerDocument),
  'vs-notify-channel': () => DEFAULT_NOTIFY_CHANNEL, 'vs-multi-window': () => DEFAULT_MULTI_WINDOW,
  'vs-sync-look': () => false,
  'vs-hover-preview': () => DEFAULT_HOVER_PREVIEW,
  'vs-motion-speed-value': () => DEFAULT_MOTION_SPEED.toFixed(2), 'vs-motion-speed': () => DEFAULT_MOTION_SPEED,
  'vs-console-speed-value': () => DEFAULT_CONSOLE_SPEED.toFixed(2), 'vs-console-speed': () => DEFAULT_CONSOLE_SPEED,
  'vs-thickness': editor('thickness'), 'vs-point': editor('pointSize'),
  'vs-hold-delay': () => constants.HOLD_DRAW.delayMs, 'vs-voice-silence': () => SILENCE_MS_DEFAULT,
  'chat-provider': () => llmDefaults().provider, 'chat-save-chats': () => llmDefaults().saveChats,
  // openImage/modal.js onOpen and cropRows.js state these as literals.
  'open-image-incognito': () => false, 'open-image-rename': () => false, 'open-image-keep': () => true,
  'open-image-crop-toggle': () => false, 'open-image-crop-size': () => 'page',
  'projects-filter': () => 'all', 'projects-sort': () => DEFAULT_SORT_MODE, 'projects-search-mode': () => 'common',
  'connect-autoconnect': () => true, 'connect-sync': () => true, 'connect-filter': () => 'all',
  'expiration-period': () => DEFAULT_PERIOD, 'expiration-auto': () => true, 'expiration-keep': () => true,
  'sel-style': () => 'solid', 'fs-sel-style': () => 'solid', 'open-in-incognito': () => false,
  'ctx-tt-enabled': editor('tooltipEnabled'), 'ctx-tt-page': editor('tooltipShowPage'),
  'ctx-tt-screen': editor('tooltipShowScreen'), 'ctx-tt-coords': editor('tooltipShowCoords'),
  'ctx-allow-formulas': editor('allowFormulas'),
  'line-color': editor('color'), 'sel-color': toolbarColor, 'fs-sel-color': toolbarColor,
  'point-color': toolbarColor, 'sel-point-color': fieldOr('point-color', 'color'),
  'fs-sel-point-color': fieldOr('point-color', 'color'),
  'sel-fill': fieldOr('vs-fill', 'defaultFillColor'), 'fs-sel-fill': fieldOr('vs-fill', 'defaultFillColor'),
  'filter-color': editor('filterColor'), 'ctx-tint-color': editor('filterColor'),
  'vs-line-color': editor('color'), 'vs-fill': editor('defaultFillColor'), 'vs-sel-glow': editor('selGlowColor'),
  'vs-hover-ring': editor('hoverRingColor'), 'vs-focus-ring': editor('focusRingColor'),
  'blank-image-color': () => '#ffffff',
  'line-thickness': editor('thickness'), 'point-size': editor('pointSize'),
  'ctx-thickness': editor('thickness'), 'ctx-point-size': editor('pointSize'),
  // A line's own sizes, as its colours, go back to what a new line would take: the toolbar's.
  'sel-thickness': fieldOr('line-thickness', 'thickness'), 'fs-sel-thickness': fieldOr('line-thickness', 'thickness'),
  'sel-point-size': fieldOr('point-size', 'pointSize'), 'fs-sel-point-size': fieldOr('point-size', 'pointSize'),
  // Reached by a logo drop only: a double-click in a text field selects its text.
  'formula-x': editor('formulaX'), 'formula-y': editor('formulaY'),
  'ctx-formula-x': editor('formulaX'), 'ctx-formula-y': editor('formulaY'),
});
// Menu rows that toggle in place: their state is the toolbar check they mirror.
export const MIRRORS = Object.freeze({ 'ctx-show-points': 'show-points', 'ctx-show-lines': 'show-lines' });
