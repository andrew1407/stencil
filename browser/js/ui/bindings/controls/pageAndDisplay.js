import { unitToCm } from '../../../utils.js';
import { enhanceSelect } from '../../control/customSelect.js';
import { pageFitIcon, pageAnchorIcon } from '../../pageFit/icons.js';
import { paintPageFitState } from '../../settings/settingMirrors.js';
const byId = (id) => document.getElementById(id);

export function wirePageAndDisplayControls(app) {
  byId('page-size').addEventListener('change', e => app.settings.setPageSize(e.target.value));
  byId('custom-page-width').addEventListener('change', e => {
    // Inputs are typed in the active unit; the setter stores cm.
    const v = parseFloat(e.target.value);
    app.settings.setCustomPageWidth(Number.isNaN(v) ? 21 : unitToCm(v, app.unit));
  });
  byId('custom-page-height').addEventListener('change', e => {
    const v = parseFloat(e.target.value);
    app.settings.setCustomPageHeight(Number.isNaN(v) ? 29.7 : unitToCm(v, app.unit));
  });
  const unitSel = byId('unit-select');
  if (unitSel) unitSel.addEventListener('change', e => app.settings.setUnit(e.target.value));
  // The native <select>s stay the state source, so the change listeners and setVal(...) keep
  // working behind the app's own dropdown.
  enhanceSelect(byId('page-size'), { search: true });
  enhanceSelect(unitSel);
  // The page-fit pair wears its glyphs (data-cs-skip keeps the app-wide pass off them).
  const fitSel = byId('page-fit'), anchorSel = byId('page-anchor');
  fitSel?.addEventListener('change', e => app.settings.set('pageFit', e.target.value));
  anchorSel?.addEventListener('change', e => app.settings.set('pageAnchor', e.target.value));
  enhanceSelect(fitSel, { icons: pageFitIcon });
  enhanceSelect(anchorSel, { icons: pageAnchorIcon, fitRows: true });
  paintPageFitState(app.pageFit, app.pageAnchor);
  byId('show-points').addEventListener('change', e => app.settings.setShowPoints(e.target.checked));
  byId('show-lines').addEventListener('change', e => app.settings.setShowLines(e.target.checked));
  const compareSel = byId('compare-mode');
  if (compareSel) compareSel.addEventListener('change', e => app.settings.setCompareMode(e.target.value));
}
