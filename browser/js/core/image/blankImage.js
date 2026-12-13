// Blank projects: a solid-colour raster generated on a scratch canvas and handed to the
// normal load path, so a blank behaves like any other image.
import { notify } from '../../utils.js';
import { normalizeHex } from '../settings/accents.js';
import { defaultBlankSizePx } from '../layout.js';
import { cropAspect, centeredCrop, isLandscapeOrientation } from '../parse/cropGeometry.js';
import { requireConnection } from '../remote/link.js';
import { PROJECT_ACTION } from '../../worker/messages.js';
import { pageNaturalSize } from '../settings/units.js';
import { loadImageFromFile, loadOverCurrent, onHostAsGuest } from './loadFlow.js';
import { viewerLocked, viewerRefuses, assertHostWritable } from '../app/viewerLock.js';

const blankFillBlob = (w, h, color) => {
  const cnv = document.createElement('canvas');
  cnv.width = w; cnv.height = h;
  const ctx = cnv.getContext('2d');
  ctx.fillStyle = color || '#ffffff';
  ctx.fillRect(0, 0, w, h);
  return new Promise((resolve, reject) => {
    cnv.toBlob(blob => (blob ? resolve(blob) : reject(new Error('Could not create the image'))), 'image/png');
  });
};

// width/height in px (clamped 1–8192); omitted → current page size. `address` also
// creates+links the project on that server.
export const createBlankImage = (app, { color = '#ffffff', width, height, address } = {}) => {
  if (app.storage.incognito) address = undefined;   // incognito never creates on a server
  if (address) { requireConnection(app.connections, address); assertHostWritable(app, address); }
  const page = pageNaturalSize(app);
  const dims = (width != null && height != null) ? { width, height } : defaultBlankSizePx(page);
  const rw = Math.max(1, Math.min(8192, Math.round(dims.width)));
  const rh = Math.max(1, Math.min(8192, Math.round(dims.height)));
// The load path crops every image to the page aspect, so shape the raster that way here:
// the name then states the size the blank keeps, and no pixel is filled to be cropped off.
  const fit = centeredCrop(rw, rh, cropAspect(page.width, page.height, isLandscapeOrientation(rw, rh)));
  const w = Math.max(1, Math.round(fit.width));
  const h = Math.max(1, Math.round(fit.height));
  const fill = normalizeHex(color) || '#ffffff';
// A filter left over from the previous image would repaint the fill, so start clean; a guest's host project
// keeps its own (§6a/§6b), so that blank starts clean once loadOverCurrent has moved the editor off it.
  const clean = () => { if (app.imageFilter !== 'none') app.settings.setImageFilter('none'); };
  const onHost = () => viewerLocked(app) || onHostAsGuest(app);
  const leavesHost = onHost();
  if (!leavesHost) clean();
// blankColor marks a recolourable blank; persisted into project meta.
  return blankFillBlob(w, h, fill).then(blob => {
    const file = new File([blob], `blank-${w}x${h}.png`, { type: 'image/png' });
    if (address) loadImageFromFile(app, file, { address, blankColor: fill });
    else loadOverCurrent(app, file, { blankColor: fill });
    if (leavesHost && !onHost()) clean();
    return { width: w, height: h };
  });
};

export const activeIsBlank = (app) => !!app.blankColor;

// The picker's colour on trial: the stage paints it over the blank, with no reload, undo step,
// save or push; the blank's own colour (a cancelled pick reverts to it) or null ends the trial.
export const previewBlankColor = (app, color) => {
  const next = activeIsBlank(app) && app.image ? normalizeHex(color) : null;
  app.renderer.previewFill(next && next !== normalizeHex(app.blankColor) ? next : null);
};

// Recolour the active blank in place, keeping every drawn line; no-op unless a blank. The trial
// fill stays on screen until the recoloured image replaces it.
export const setBlankColor = (app, color) => {
  if (!activeIsBlank(app) || !app.image) return;
  if (viewerRefuses(app)) { app.renderer.previewFill(null); return; }
  const next = normalizeHex(color);
  // On a host's blank only the colour goes: the host redraws its picture (§6a, redrawSharedBlank), and
  // the trial fill stands until that picture arrives.
  const pair = app.pairing?.state;
  if (pair?.role === 'guest' && app.remoteLink?.address === pair.address) {
    if (!next || next === app.blankColor) { app.renderer.previewFill(null); return; }
    app.renderer.previewFill(next);
    app.projectTransfer.pushProjectFieldToServer(app.activeProjectId, { blankColor: next }, 'Could not set the blank\'s colour on the host');
    return;
  }
  if (!next || next === app.blankColor) { app.renderer.previewFill(null); return; }
  const w = app.canvas.width, h = app.canvas.height;
  blankFillBlob(w, h, next).then(blob => {
    loadImageFromFile(app, new File([blob], `blank-${w}x${h}.png`, { type: 'image/png' }),
      { replaceInPlace: true, keepAnnotations: true, blankColor: next, keepZoom: true });
    if (app.activeProjectId != null) {
      app.storage.store.setBlankColor(app.activeProjectId, next);
      app.tabs.projectsChanged({ id: app.activeProjectId, action: PROJECT_ACTION.UPDATED });
      // A linked project's colour follows its new picture (settle.js): sent first, its echo reloaded the old one.
      if (!app.remoteLink) app.projectTransfer.pushProjectFieldToServer(app.activeProjectId, { blankColor: next }, 'Could not set blank color on the server');
    }
    app.updateButtons();
  }).catch(() => {
    app.renderer.previewFill(null);
    app.updateInfo();
    notify('Could not recolor the blank image', 'fail');
  });
};


// A guest recoloured a shared blank (§6a): the host redraws it from the colour, never from a guest's
// bytes, in its open editor or, shut, at the size it stores; `write(bytes, w, h)` stores the picture.
export const redrawSharedBlank = async (app, rec, write) => {
  const next = normalizeHex(rec.blankColor);
  if (!next) return;
  if (String(rec.id) === String(app.activeProjectId) && app.image) { setBlankColor(app, next); return; }
  app.storage.store.setBlankColor(rec.id, next);
  if (!(rec.imageW > 0 && rec.imageH > 0)) return;
  const blob = await blankFillBlob(rec.imageW, rec.imageH, next);
  await write(new Uint8Array(await blob.arrayBuffer()), rec.imageW, rec.imageH);
};
