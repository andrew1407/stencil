// Visuals ▸ Reset All: its question, what it puts back, and whether it would change anything at all.
// Desktop twin: dialogs/settings/SettingsDialogState.cpp (atDefaults) and SettingsDialogDrawRows.cpp (askResetVisuals).
import { defaultAccent, defaultMotionMode, defaultDrawing, defaultThemeMode } from '../skin/defaults.js';
import { motionPrefs, motionOverridden, MOTION_EVENT, DEFAULT_MULTI_WINDOW, DEFAULT_HOVER_PREVIEW, DEFAULT_MOTION_SPEED, DEFAULT_CONSOLE_SPEED } from '../motion/motionPrefs.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { onToolbarLayout } from '../../core/settings/toolbarLayout.js';

// The confirm's ask and `reset` run at most once: on a yes while the confirm is still up, so it closes in the motion
// the reset restores, or by the caller after a confirm that never runs beforeClose (window.confirm).
export const resetAsk = (reset) => {
  let isPending = true;
  const resetOnce = () => { if (isPending) { isPending = false; reset(); } };
  return [['Put every visual setting back to its default, the top menu look included?',
    { title: 'Reset visuals', danger: true, confirmLabel: 'Reset', confirmIcon: 'rotate-ccw', beforeClose: resetOnce }], resetOnce];
};
export const motionDefaults = () => [['drawing', defaultDrawing()], ['multiWindow', DEFAULT_MULTI_WINDOW],
  ['hoverPreview', DEFAULT_HOVER_PREVIEW], ['mode', defaultMotionMode()],
  ['speed', DEFAULT_MOTION_SPEED], ['consoleSpeed', DEFAULT_CONSOLE_SPEED]];
// Nothing Reset All would change.
export const atDefaults = (app, defaults, rows) => {
  const held = motionPrefs();
  return Object.entries(defaults).every(([k, v]) => String(app[k]).toLowerCase() === String(v).toLowerCase())
    && !app.customAccent && app.accent === defaultAccent() && app.accents?.themeMode === defaultThemeMode()
    && !motionOverridden() && motionDefaults().every(([k, v]) => held[k] === v)
    && rows.every((row) => row.isDefault());
};
// Reset All is off while it would change nothing: re-read after any edit in the window or a setting moved elsewhere.
export const wireResetState = (overlay, btn, isAtDefaults) => {
  const sync = () => { btn.disabled = isAtDefaults(); };
  for (const type of ['input', 'change']) overlay.addEventListener(type, () => queueMicrotask(sync));
  for (const event of [EVENTS.accentChanged, EVENTS.themeChanged, MOTION_EVENT]) subscribe(event, sync);
  onToolbarLayout(sync);
  return sync;
};
