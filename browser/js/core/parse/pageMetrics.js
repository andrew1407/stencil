import { core } from '../abi/stencilCore.js';
import { pageFitDimensions, pageMapping, normalizePageFit } from './pageFit.js';
import constants from '../../../../common/config/constants.json' with { type: 'json' };
const { PAGE_SIZES } = constants;

// A wasm-parity surface (core/page/pageMetrics): the core owns the named-size table and the
// pixel→cm scaling when loaded; the JS is the reference and the fallback.

const computePageDimensions = (app, fit = normalizePageFit(app.pageFit)) => {
  if (fit !== 'crop') return pageFitDimensions(app.pageSize, app.canvas.width, app.canvas.height,
    app.customPageWidth, app.customPageHeight, fit);
  const fn = core.op('pageDimensions');
  if (fn) {
    return fn(app.pageSize, app.canvas.width, app.canvas.height,
      app.customPageWidth, app.customPageHeight);
  }
  if (app.pageSize === 'custom') return { width: app.customPageWidth, height: app.customPageHeight };
  const ps = { ...PAGE_SIZES[app.pageSize] };
  if (app.canvas.width > app.canvas.height) return { width: ps.height, height: ps.width };
  return ps;
};

// Hover asks on every move; the answer changes only with the page or the canvas size.
const dimsCache = new WeakMap();

const cachedPage = (app) => {
  const key = `${app.pageSize}|${app.canvas.width}|${app.canvas.height}|${app.customPageWidth}|${app.customPageHeight}|${app.pageFit}|${app.pageAnchor}`;
  let hit = dimsCache.get(app);
  if (!hit || hit.key !== key) {
    const dims = computePageDimensions(app);
    hit = { key, dims, map: pageMapping(dims, app.canvas.width, app.canvas.height, app.pageFit, app.pageAnchor) };
    dimsCache.set(app, hit);
  }
  return hit;
};

export const getPageDimensions = (app) => ({ ...cachedPage(app).dims });

// The page an EDIT measures cm against: today's crop-mode page whatever the fit, because a fit
// changes the readouts only (contract stc §3).
export const getEditPageDimensions = (app) => computePageDimensions(app, 'crop');

// The pixel→page affine map under the app's page fit: page = o + s·pixel, in cm.
export const getPageMapping = (app) => ({ ...cachedPage(app).map });

const rawPage = (m, x, y) => ({ x: m.ox + m.sx * x, y: m.oy + m.sy * y });

// What the f(x,y) names resolve to: the page in cm, the image in pixels — absent until one
// is open, so IMAGE_WIDTH / IMAGE_HEIGHT stay unknown — and the active display unit.
export const formulaContext = (app, ps = app.canvas ? getPageDimensions(app) : {}) => ({
  pageWidthCm: ps.width,
  pageHeightCm: ps.height,
  imageWidth: app.image ? app.canvas.width : undefined,
  imageHeight: app.image ? app.canvas.height : undefined,
  unit: app.unit
});

// The mapping is cached per page; applying it is two multiply-adds, cheaper than a wasm crossing
// (wasm-parity pins the core's pageMapping to pageFit.js); an axis with formulas off or blank is identity before any dispatch.
export const pixelToPageCoords = (app, x, y) => {
  const { dims: ps, map } = cachedPage(app);
  const raw = rawPage(map, x, y);
  const blankX = !app.allowFormulas || !String(app.formulaX ?? '').trim();
  const blankY = !app.allowFormulas || !String(app.formulaY ?? '').trim();
  if (blankX && blankY) return raw;
// Both axes are in reach of either formula, so f(x) may read y and f(y) may read x.
  const ctx = { ...formulaContext(app, ps), x: raw.x, y: raw.y };
  return {
    x: blankX ? raw.x : app.formula.applyCtx(app.formulaX, 'x', raw.x, app.allowFormulas, ctx),
    y: blankY ? raw.y : app.formula.applyCtx(app.formulaY, 'y', raw.y, app.allowFormulas, ctx)
  };
};

// The wasm op takes the first four; `formula` is the JS twin's engine (an empty expr = identity).
const applyPoints = core.bind('formulaApplyPoints', (exprX, exprY, raws, ctx, formula) => raws.map((raw) => {
  const at = { ...ctx, x: raw.x, y: raw.y };
  return {
    x: exprX ? formula.applyCtx(exprX, 'x', raw.x, true, at) : raw.x,
    y: exprY ? formula.applyCtx(exprY, 'y', raw.y, true, at) : raw.y
  };
}));

// pixelToPageCoords over every point of a line, the formulas crossing into the core once
// (core FormulaParser::applyPoints) rather than once per value.
export const pixelToPageCoordsAll = (app, points) => {
  const { dims: ps, map } = cachedPage(app);
  const raws = points.map((p) => rawPage(map, p.x, p.y));
  const blankX = !app.allowFormulas || !String(app.formulaX ?? '').trim();
  const blankY = !app.allowFormulas || !String(app.formulaY ?? '').trim();
  if (blankX && blankY) return raws;
  return applyPoints(blankX ? '' : app.formulaX, blankY ? '' : app.formulaY, raws, formulaContext(app, ps), app.formula);
};
