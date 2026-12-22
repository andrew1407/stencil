// Live app → plain state readers: buildLayoutState feeds the pure serializeSession();
// buildProjectMeta builds the registry row (the projects list reads only this, never the payload).
import { serializeSession, buildLayoutPayload, wireCropRect } from '../../layout.js';
import { layoutLineLengthCm } from '../../settings/units.js';
import { DEFAULT_PERIOD } from '../store/projectsStore.js';
import { makeThumbnail } from '../../image/thumbnail.js';
import { isPairAddress } from '../../connection/urlRules.js';

export const buildLayoutState = (app) => {
  const viewport = document.getElementById('canvas-viewport');
  const state = {
    imageWidth: app.canvas.width,
    imageHeight: app.canvas.height,
    // Rotated-image pixels; the stored image stays the untouched original.
    cropRect: wireCropRect(app.cropRect),
    // 0..3 clockwise quarter-turns applied to the original before the crop is taken.
    rotationQuarters: app.rotationQuarters || 0,
    // The original mirrored left-right BEFORE the turn; true only, so an unflipped layout reads as before.
    mirrored: app.mirrored || undefined,
    // The image turn over the cropped picture; absent when unturned.
    imageTurn: app.imageTurn || undefined,
    lines: app.lines,
    pageSize: app.pageSize,
    customPageWidth: app.customPageWidth,
    customPageHeight: app.customPageHeight,
    pageFit: app.pageFit,
    pageAnchor: app.pageAnchor,
    unit: app.unit,
    color: app.color,
    pointColor: app.pointColor,
    thickness: app.thickness,
    pointSize: app.pointSize,
    style: app.style,
    showPoints: app.showPoints,
    showLines: app.showLines,
    imageFilter: app.imageFilter,
    filterColor: app.filterColor,
    // A fit is saved as no zoom, so it reopens as the fit of whatever room it opens in (storage.js).
    zoom: app.zoomPan?.fitShown != null && app.scale === app.zoomPan.fitShown ? undefined : app.scale,
    scrollLeft: viewport ? viewport.scrollLeft : 0,
    scrollTop: viewport ? viewport.scrollTop : 0,
    imageBaseName: app.imageBaseName || null,
    imageExt: app.imageExt || null,
    // Provenance: the image's own URL and the page it came from; empty for local uploads.
    imageSource: app.imageSource || null,
    imageResource: app.imageResource || null,
    tooltipEnabled: app.tooltipEnabled,
    tooltipShowPage: app.tooltipShowPage,
    tooltipShowScreen: app.tooltipShowScreen,
    tooltipShowCoords: app.tooltipShowCoords,
    allowFormulas: app.allowFormulas,
    formulaX: app.formulaX,
    formulaY: app.formulaY,
    drawMode: app.drawMode,
    holdDrawDelay: app.holdDrawDelay,
    selGlowColor: app.selGlowColor,
    hoverRingColor: app.hoverRingColor,
    focusRingColor: app.focusRingColor,
    defaultFillColor: app.defaultFillColor,
  };
  return serializeSession(state);
};

// The export subset: what the server push and ExportService's download/copy both send.
export const currentLayoutPayload = (app) => buildLayoutPayload({
  imageWidth: app.canvas.width,
  imageHeight: app.canvas.height,
  lines: app.lines,
  imageFilter: app.imageFilter,
  filterColor: app.filterColor,
  cropRect: wireCropRect(app.cropRect),
  rotationQuarters: app.rotationQuarters,
  mirrored: app.mirrored || undefined,
  imageTurn: app.imageTurn || undefined,
  pageSize: app.pageSize,
  customPageWidth: app.customPageWidth,
  customPageHeight: app.customPageHeight,
  pageFit: app.pageFit,
  pageAnchor: app.pageAnchor,
  allowFormulas: app.allowFormulas,
  formulaX: app.formulaX,
  formulaY: app.formulaY,
});

// The server linkage, so the projects list shows this row as the SAME project as its remote row, and its last-known
// version (LWW guard). A pairing's link dies with the pairing: the row keeps the link it had before.
const savedLink = (app, prev) => {
  const l = isPairAddress(app.remoteLink?.address) ? { address: prev.address, remoteId: prev.remoteId, version: prev.remoteVersion } : app.remoteLink;
  return { address: l?.address || null, remoteId: l?.remoteId || null, remoteVersion: l?.version || 0 };
};

export const buildProjectMeta = (app, { prev = {}, id, layout, thumbnail = makeThumbnail(app) }) => ({
  id,
  name: prev.name || app.imageBaseName || 'Untitled',
  // Preserved across saves (each set only via its own setter); "" / [] = none.
  color: prev.color || '',
  description: prev.description || '',
  keywords: Array.isArray(prev.keywords) ? [...prev.keywords] : [],
  // Non-empty colour ⇔ blank project.
  blank: !!app.blankColor,
  blankColor: app.blankColor || '',
  // Opened from a .stencil file (drives the bronze projects-list outline).
  fromFile: !!app.fromFile,
  thumbnail,
  createdAt: prev.createdAt ?? Date.now(),
  // Expiration is owned by the expiration modal / open-time snap; a plain edit carries it forward.
  expiresAt: prev.expiresAt ?? 0,   // a new project never expires
  refreshPeriod: prev.refreshPeriod ?? DEFAULT_PERIOD,
  autoRefresh: prev.autoRefresh ?? true,
  hasImage: !!app.imageDataUrl,
  imageW: app.canvas.width,
  imageH: app.canvas.height,
  // Cached (cm) so the projects-list tooltip needn't reload the payload to measure it.
  lineLengthCm: layoutLineLengthCm(layout),
  // Mirrored so the projects list and the extension "resume" match need no payload.
  source: app.imageSource || null,
  resource: app.imageResource || null,
  ...savedLink(app, prev),
});
