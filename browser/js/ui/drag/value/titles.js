// The Lines-table column titles as drop targets: "Line" gives every line the dragged value as its
// colour (a colour) or thickness (a number), "Point" as its point colour or point size, whichever
// kind the source was. Lit whenever a line can take it, even one that already wears it. Desktop twin:
// desktop/src/app/selection/linesTableParts.hpp.
import { createDragPreview, PREVIEW } from '../../../core/app/dragPreview.js';
import { canTakeToolbarLook, applyToolbarColor } from '../../../core/line/toolbarColor.js';
import { laidOut } from './session.js';

// Each title's data-col and the line property a colour or a number sets there.
export const TITLE_KINDS = Object.freeze({ line: { color: 'color', number: 'thickness' }, point: { color: 'pointColor', number: 'pointSize' } });

/** The title targets for `value` ('color' or 'number' `type`), for core's value drag session. */
export const titleTargets = (app, type, value, doc = document) => {
  const out = [];
  for (const el of doc.querySelectorAll('#lines-list th[data-col]')) {
    const kind = TITLE_KINDS[el.dataset.col]?.[type];
    if (!kind || !laidOut(el)) continue;
    const look = { [kind]: value };
    if (!canTakeToolbarLook(app, kind, look)) continue;
    out.push({
      el,
      preview: createDragPreview(app, PREVIEW.toolbarColor(kind, look)),
      apply: () => applyToolbarColor(app, kind, look),
    });
  }
  return out;
};
