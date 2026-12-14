// What a colour field shows while a colour drag hovers it, when its colour changes the picture: the
// tint repaints the filtered image, a selected-line swatch repaints that line. The field shows the
// colour too; settings defaults and the toolbar's new-line colours preview nothing.
// Desktop twin: desktop/src/support/drag/colorDrag.{hpp,cpp}.
import { cssColorParts, cssWithAlpha } from '../../../utils.js';
import { createDragPreview, PREVIEW } from '../../../core/app/dragPreview.js';

const TINTS = new Set(['filter-color', 'ctx-tint-color']);
// The selected-line bar's swatches (docked and fullscreen) and the line property each sets.
export const SELECTION_SWATCHES = Object.freeze({
  'sel-color': 'color', 'fs-sel-color': 'color', 'sel-point-color': 'pointColor', 'fs-sel-point-color': 'pointColor',
  'sel-fill': 'fillColor', 'fs-sel-fill': 'fillColor',
});

// A fill picked over an unfilled area (alpha 0) lands solid, as the bar's own input raises it.
const shownFill = (color) => {
  const { hex, alpha } = cssColorParts(color);
  return alpha > 0 ? color : cssWithAlpha(hex, 1);
};

const previewOf = (app, id, color) => {
  if (TINTS.has(id)) return app.imageFilter === 'custom' ? PREVIEW.setting('filterColor', cssColorParts(color).hex) : null;
  const prop = SELECTION_SWATCHES[id];
  if (!prop || app.selectedLineIdx < 0) return null;
  return PREVIEW.lineValue(app.selectedLineIdx, prop, prop === 'fillColor' ? shownFill(color) : color);
};

/** `{ preview, face }` for `field` hovered by `color`, or null when its colour changes no picture. */
export const fieldPreview = (app, field, color) => {
  const show = app ? previewOf(app, field.id, color) : null;
  if (!show) return null;
  return {
    preview: createDragPreview(app, show),
    face: () => {
      const was = field.value;
      field.value = cssColorParts(color).hex;
      return () => { field.value = was; };
    },
  };
};
