// Every line made to wear a look's line colour (`color`), point colour (`pointColor`), line style
// (`style`), thickness or point size: what a toolbar swatch, a Line style row or a dragged colour or
// number dropped on the canvas or a Lines-table title applies as one history step and previews while
// it hovers. The look is the toolbar's (the app) unless a drag names its own value.
// Desktop twin: desktop/src/app/drag/ToolbarBuilderRestyle.cpp.
import { CHANGE, changed } from '../app/changes.js';
import { refusesEdit, canEdit } from '../app/viewerLock.js';
import { clampThickness, clampPointSize } from '../settings/limits.js';
import { pointColorOf } from './render.js';

const same = (a, b) => String(a ?? '').toLowerCase() === String(b ?? '').toLowerCase();
// '' look pointColor = points follow each line's own colour; a line with no style draws solid; a
// size is clamped to the editor's LIMITS, a line with no point size drawing at the toolbar's.
const WANTED = Object.freeze({
  color: (look) => look.color, pointColor: (look, line) => look.pointColor || line.color,
  style: (look) => look.style || 'solid',
  thickness: (look) => clampThickness(Number(look.thickness)), pointSize: (look) => clampPointSize(Number(look.pointSize)),
});
const WORN = Object.freeze({
  color: (line) => line.color, pointColor: (line) => pointColorOf(line), style: (line) => line.style || 'solid',
  thickness: (line) => line.thickness, pointSize: (line, app) => line.pointSize ?? app.pointSize,
});
const wanted = (look, kind, line) => WANTED[kind](look, line);
const SIZES = new Set(['thickness', 'pointSize']);
const unusable = (look, kind) => !(kind in WANTED) || (SIZES.has(kind) && !Number.isFinite(Number(look[kind])));

/** True when some line does not already wear the look's `kind`. */
export const linesStray = (app, kind, look = app) =>
  !unusable(look, kind) && (app.lines ?? []).some((l) => !same(WORN[kind](l, app), wanted(look, kind, l)));

/** Whether a drop of `kind` would change anything now: a line strays and the project is editable. */
export const canFollowToolbarColor = (app, kind, look = app) =>
  linesStray(app, kind, look) && canEdit(app);

/** Whether a drop of `kind` may land now, changing something or not: a line to take it and an editable project. */
export const canTakeToolbarLook = (app, kind, look = app) =>
  !unusable(look, kind) && (app.lines?.length ?? 0) > 0 && canEdit(app);

/** `lines` changed in place to wear the look's `kind`; a line on '' pointColor pins its points first. */
export const followToolbarColor = (app, kind, lines = app.lines, look = app) => {
  for (const line of lines) {
    if (kind === 'color' && !line.pointColor) line.pointColor = line.color;
    line[kind] = kind === 'pointColor' ? look.pointColor ?? '' : wanted(look, kind, line);
  }
};

/** The drop itself: one history step, saved and synced as any line edit; false when nothing strays. */
export const applyToolbarColor = (app, kind, look = app) => {
  if (!linesStray(app, kind, look) || refusesEdit(app)) return false;
  followToolbarColor(app, kind, app.lines, look);
  app.saveHistory();
  changed(app, CHANGE.lines);
  if (app.selectedLineIdx >= 0 && app.lines[app.selectedLineIdx]) app.showSelectionPanel(app.lines[app.selectedLineIdx]);
  app.renderer.redraw();
  return true;
};
