// A stored layout (a projectsStore payload) back into editor state, in the groups the
// window-side adapter paints between: page, drawing, provenance, formulas, tools.
import { collapseCanvas } from './session.js';
import { formulaText } from '../parse/formulaEngine.js';
import { imageTooLarge, IMAGE_TOO_LARGE } from '../image/decodeLimit.js';
import { normalizePageFit, normalizePageAnchor } from '../parse/pageFit.js';

// A unit or a filter colour is a short word; a longer one, from a peer or an old store, is refused.
const MAX_WORD = 32;
export const shortWord = (v) => typeof v === 'string' && v.length > 0 && v.length <= MAX_WORD;

export const applyStoredPage = (app, layout) => {
  if (layout.customPageWidth) app.customPageWidth = layout.customPageWidth;
  if (layout.customPageHeight) app.customPageHeight = layout.customPageHeight;
  // A layout from before the page fit reads as crop / center.
  app.pageFit = normalizePageFit(layout.pageFit);
  app.pageAnchor = normalizePageAnchor(layout.pageAnchor);
  // Stored values are cm; applyUnitToUI converts for display.
  if (shortWord(layout.unit)) app.unit = layout.unit;
  app.applyUnitToUI();
};

// A project's lines replace the last one's, and any line in progress goes with them: drawn on the
// last picture, it would be listed (settleReplacedLines) as this project's.
export const adoptStoredLines = (app, lines) => {
  app.lines = lines || [];
  app.currentLine = null;
};

export const applyStoredDrawing = (app, layout) => {
  if (layout.color) app.color = layout.color;
  // '' is MEANINGFUL ("points follow the line colour"), hence the typeof check.
  if (typeof layout.pointColor === 'string') app.pointColor = layout.pointColor;
  if (layout.thickness) app.thickness = layout.thickness;
  if (layout.pointSize) app.pointSize = layout.pointSize;
  if (layout.style) app.style = layout.style;
  app.showPoints = layout.showPoints !== undefined ? layout.showPoints : true;
  app.showLines = layout.showLines !== undefined ? layout.showLines : true;
  app.imageFilter = layout.imageFilter || (layout.blackAndWhite ? 'bw' : 'none');
  if (shortWord(layout.filterColor)) app.filterColor = layout.filterColor;
};

export const applyStoredProvenance = (app, layout) => {
  app.imageBaseName = layout.imageBaseName || null;
  app.imageExt = layout.imageExt || null;
  app.imageSource = layout.imageSource || null;
  app.imageResource = layout.imageResource || null;
  if (layout.tooltipEnabled !== undefined) app.tooltipEnabled = layout.tooltipEnabled;
  if (layout.tooltipShowPage !== undefined) app.tooltipShowPage = layout.tooltipShowPage;
  if (layout.tooltipShowScreen !== undefined) app.tooltipShowScreen = layout.tooltipShowScreen;
  if (layout.tooltipShowCoords !== undefined) app.tooltipShowCoords = layout.tooltipShowCoords;
};

// The shared sync (controller.js) keeps the toolbar pill's .on class in step.
export const applyStoredFormulas = (app, layout) => {
  app.allowFormulas = layout.allowFormulas !== undefined ? layout.allowFormulas : false;
  app.settings.syncFormulaUI(app.allowFormulas);
  app.formulaX = formulaText(layout.formulaX);
  app.formulaY = formulaText(layout.formulaY);
};

export const applyStoredTools = (app, layout) => {
  if (layout.drawMode) app.drawMode = layout.drawMode;
  if (Number.isFinite(layout.holdDrawDelay))
    app.input.setHoldDrawDelay(layout.holdDrawDelay, { persist: false });
  if (layout.selGlowColor) app.selGlowColor = layout.selGlowColor;
  if (layout.hoverRingColor) app.hoverRingColor = layout.hoverRingColor;
  if (layout.focusRingColor) app.focusRingColor = layout.focusRingColor;
  if (layout.defaultFillColor) app.defaultFillColor = layout.defaultFillColor;
  app.syncDrawModeUI();
};

// The stored image becomes the editor's; an object URL is swapped for its data URL once read back,
// unless the editor moved on. Exports and hand-offs await the promise (Storage.imageReady).
export const applyStoredImage = (storage, id, image) => {
  const app = storage.app;
  app.imageDataUrl = image;
  return storage.store.resolveImage(id, image).then((data) => {
    if (data && storage.activeId === id && app.imageDataUrl === image) app.imageDataUrl = data;
  });
};

const clearImage = (app) => {
  app.image = null;
  // The old picture's size would otherwise keep scrolling an empty viewport.
  collapseCanvas(app);
  app.originalImage = null;
  app.cropRect = null;
  app.rotationQuarters = 0;
  app.mirrored = false;
  app.imageTurn = null;
  app.imageDataUrl = null;
  app.lines = [];
  app.history.reset([], -1);
};

const repaintEmpty = (app) => {
  app.updateInfo();
  app.renderer.redraw();
  app.updateButtons();
};

// No image in the payload: either it was too large for storage, so the lines wait for a
// re-upload, or the payload carried nothing but settings.
export const applyImagelessPayload = (storage, layout) => {
  const app = storage.app;
  clearImage(app);
  if ((layout.lines || []).length > 0) {
    app.pendingLines = layout.lines;
    app.pendingImageSize = { w: layout.imageWidth, h: layout.imageHeight };
    repaintEmpty(app);
    storage.showImageMissingBanner(true);
    app.showSaveStatus('Re-upload image to restore drawing', 'var(--warning)', 'alert');
    return;
  }
  repaintEmpty(app);
  app.showSaveStatus('Settings restored', 'var(--accent)', 'refresh');
};

// A stored picture past the decoded-pixel cap (saved before the cap held) reopens image-less:
// its lines wait behind the missing-image banner for a re-upload.
export const refuseOversizedImage = (storage, img, layout) => {
  if (!imageTooLarge(img.naturalWidth || img.width, img.naturalHeight || img.height)) return false;
  applyImagelessPayload(storage, layout);
  storage.app.showSaveStatus(IMAGE_TOO_LARGE, 'var(--warning)', 'alert');
  return true;
};
