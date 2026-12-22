import { setVal, notify } from '../../utils.js';
import { normalizePageSize } from '../settings/units.js';
import { validateLayout, normalizeCropRect } from '../layout.js';
import { normalizeHex } from '../settings/accents.js';
import { playCanvasArrival } from '../../ui/motion/control/canvasFx.js';
import { requireConnection, createRemoteProject } from '../remote/link.js';
import { getSyncToServer } from '../remote/syncPref.js';
import { originalHashOf } from '../remote/peerLayout.js';
import { editorMemento } from '../historyStack.js';
import { portableSource } from '../project/store/projectSources.js';
import { reportIncognitoSession } from '../launch/incognitoFlow.js';
import { settleReplacedLines } from '../line/selection.js';
import { viewerRefuses } from '../app/viewerLock.js';
import { landZoom } from '../zoom/pan.js';
import { readTurn } from './turn.js';

// The second half of the load flow (loadFlow.js), once the original has decoded;
// `plan` is what the first half worked out.

// Best-effort.
const requestUnpin = (pinned, resource, name) => {
  const source = portableSource(pinned);
  if (!source && !resource) return;
  try {
    window.postMessage({
      source: 'stencil-editor-bridge', type: 'unpin',
      pinSource: source || '', resource: resource || source || '', name: name || '', kind: 'image',
    }, '*');
  } catch { /* postMessage unavailable (non-DOM context) — nothing to do */ }
};

// The hash the server answered in the upload's JSON body; an older server names none, and the bytes
// give the same one.
const uploadedHash = async (app, wrote, bytes) => {
  const told = (await app.net.readUploadReply(wrote))?.originalHash;
  return (typeof told === 'string' && told) || originalHashOf(bytes);
};

// All-or-nothing on the sync toggle (matches edit-in-memory).
const replaceServerOriginal = async (app, file, blankColor = '') => {
  if (!app.remoteLink || !getSyncToServer()) return;
  try {
    const conn = requireConnection(app.connections, app.remoteLink.address);
    // A recolour's fill goes first, known as ours, so neither echo reloads the picture it replaces.
    if (blankColor && app.activeProjectId != null) {
      app.remoteSync.noteOwnOriginal(null, blankColor);
      await app.projectTransfer.pushProjectFieldToServer(app.activeProjectId, { blankColor }, 'Could not set blank color on the server');
    }
    const bytes = new Uint8Array(await file.arrayBuffer());
    const wrote = await conn.putFile(app.remoteLink.remoteId, 'original', bytes, {
      ext: app.imageExt || 'png',
      w: app.originalImage ? app.originalImage.width : 0,
      h: app.originalImage ? app.originalImage.height : 0,
    });
    app.remoteSync.noteOwnOriginal(await uploadedHash(app, wrote, bytes));
    await app.remoteSync.saveToServer();   // push the new layout + rendered result
  } catch (err) { notify(`Could not update the server image — ${err.message}`, 'fail'); }
};

// The server is codec-free, so dimensions are passed in.
const createRemoteForSession = async (app, address, file) => {
  const conn = requireConnection(app.connections, address);
  const bytes = new Uint8Array(await file.arrayBuffer());
  const hashing = originalHashOf(bytes);
  app.remoteLink = await createRemoteProject(conn, {
    name: app.imageBaseName || 'Untitled',
    source: app.imageSource || '',
    resource: app.imageResource || '',
    bytes,
    ext: app.imageExt || 'png',
    w: app.originalImage ? app.originalImage.width : 0,
    h: app.originalImage ? app.originalImage.height : 0,
  });
  app.pairing?.links.note(app.activeProjectId, app.remoteLink);
  // The picture uploaded here, never a re-read that could name a peer's replacement in between.
  app.remoteSync.noteServerImage({ hasImage: true, originalHash: await hashing });
  notify(`Saved to ${conn.url}`, 'ok');
  return app.remoteLink;
};

export const settleLoadedImage = async (app, file, opts, plan) => {
  const { replaceInPlace, keptLines, oldImageSource, oldImageResource,
          remoteCreateAddress, remoteLayout } = plan;
// Rotation FIRST: the crop rect lives in rotated-original pixel space.
  app.rotationQuarters = (remoteLayout && Number.isInteger(remoteLayout.rotationQuarters))
    ? remoteLayout.rotationQuarters
    : 0;
  app.mirrored = remoteLayout?.mirrored === true;
  app.imageTurn = readTurn(remoteLayout?.imageTurn);
// Pre-load edits from the load-by-URL modal: opts.page, opts.landscape, opts.noCrop.
  if (opts.page) {
    const n = normalizePageSize(opts.page);
    if (n) { app.pageSize = n; setVal('page-size', n); }
  }
// Before the crop: defaultCropRect uses the aspect.
  if ((opts.remoteId || opts.adoptLayout) && remoteLayout) app.remoteSync.adoptServerPageFormat(remoteLayout);
  const remoteCrop = normalizeCropRect(remoteLayout?.cropRect);   // null unless four finite numbers: no NaN crop from a peer
  if (remoteCrop || opts.crop) {
    app.cropRect = app.imageModel.roundRect(remoteCrop || opts.crop);
  } else if (opts.noCrop) {
    const { width: iw, height: ih } = app.imageModel.rotatedOriginalDims();
    app.cropRect = app.imageModel.roundRect({ x: 0, y: 0, width: iw, height: ih }, iw, ih);
  } else {
    app.cropRect = app.imageModel.defaultCropRect(opts.landscape);
  }
  app.imageModel.rebuildCroppedImage();

// Never run the pending-lines re-upload flow on an in-place replace.
  if (replaceInPlace) {
    app.lines = keptLines || [];
  }
// Pending lines from a session whose image couldn't be stored apply when the re-uploaded
// image matches the crop size.
  else if (app.pendingLines && app.pendingLines.length > 0) {
    const ps = app.pendingImageSize;
    if (!ps || (ps.w === app.canvas.width && ps.h === app.canvas.height)) {
      app.lines = app.pendingLines;
      app.pendingLines = null;
      app.pendingImageSize = null;
      app.storage.showImageMissingBanner(false);
      app.showSaveStatus('Drawing restored!', 'var(--success)', 'check');
    } else {
      if (await app.confirm(`Saved drawing was for a ${ps.w}×${ps.h} image but this image is ${app.canvas.width}×${app.canvas.height}. Apply saved lines anyway?`, { title: 'Size mismatch' }))
        app.lines = app.pendingLines;
      app.pendingLines = null;
      app.pendingImageSize = null;
      app.storage.showImageMissingBanner(false);
    }
  } else {
    app.lines = [];
  }

// No stored layout resets the filter to 'none' so the prior project's doesn't bleed in
// (matches desktop openServerProject).
  if (opts.remoteId || opts.adoptLayout) {
    if (remoteLayout) {
      const verdict = validateLayout(remoteLayout, {
        hasImage: true,
        imgW: app.canvas.width,
        imgH: app.canvas.height,
        hasExistingLines: false,
      });
      if (verdict.ok) app.lines = verdict.lines;
      app.remoteSync.adoptServerFilter(remoteLayout);
      app.remoteSync.adoptServerFormulas(remoteLayout);
    } else {
      app.remoteSync.adoptServerFilter({});
      app.remoteSync.adoptServerFormulas({});
    }
  }

  app.currentLine = null;
  app.history.reset(editorMemento(app));
// A layout laid over the fresh picture as its first undo step, before the first paint and the arrival.
  if (opts.firstStep) app.export.installLayout(opts.firstStep, { mode: 'combine', history: true });
// A blank load passes it; an ordinary load clears it; a replace-in-place recolour keeps it.
  if (opts.blankColor != null) app.blankColor = opts.blankColor;
  else if (!replaceInPlace) app.blankColor = '';
// A replace-in-place keeps the project's existing file origin.
  if (!replaceInPlace) app.fromFile = !!opts.fromFile;
// Before the fit and the arrival: the image's controls re-wrap the toolbar, and the view they leave is what both measure.
  app.updateButtons();
// A blank recolor keeps the SAME dimensions, so refitting would only throw away the zoom/pan.
  if (!opts.keepZoom) landZoom(app, () => app.zoomPan.fitToWindow());
  app.updateInfo();
  settleReplacedLines(app);
  app.renderer.redraw();
// The dust-assembly arrival (ghostIn); only an in-place replace is exempt.
  if (!replaceInPlace && opts.landing !== false) {
// Synchronously: a frame's delay would flash the finished image before hiding it.
    playCanvasArrival(app.canvas, { from: opts.from, layers: app.renderer.layers() });
  }
  app.updateCoordStatus();
  app.storage.save();

// Local-only (the server already holds it); applied even when empty so a peer CLEARING
// the colour propagates too.
  if ((opts.remoteId || opts.adoptLayout) && opts.color != null && app.activeProjectId != null) {
    app.storage.store.setColor(app.activeProjectId, normalizeHex(opts.color) || '');
    app.updateProjectTitle();
  }
// Same local-only adopt as the accent colour.
  if ((opts.remoteId || opts.adoptLayout) && Array.isArray(opts.keywords) && opts.keywords.length && app.activeProjectId != null) {
    app.storage.store.setKeywords(app.activeProjectId, opts.keywords);
  }

// Replace-in-place post-steps.
  if (replaceInPlace) {
    if (opts.rename) {
      if (app.activeProjectId != null) app.projectTransfer.renameProject(app.activeProjectId, app.imageBaseName);
      app.updateProjectTitle();
    }
    requestUnpin(oldImageSource, oldImageResource, app.imageBaseName);
    if (app.remoteLink) await replaceServerOriginal(app, file, opts.blankColor);
  }

// Best-effort: a failure leaves the project local and surfaces a toast.
  if (remoteCreateAddress && !viewerRefuses(app, { address: remoteCreateAddress })) {
    try { await createRemoteForSession(app, remoteCreateAddress, file); }
    catch (err) { notify(`Could not save to server — ${err.message}`, 'fail'); }
  }
  reportIncognitoSession(app);
};
