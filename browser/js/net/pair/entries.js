// The host's local projects as share entries (record, layout, original bytes), and the backing
// that writes a guest's accepted change through to the local store. The open project is the
// host editor's own: its editor saves what it pulls, so the backing leaves it alone.
import { buildLayoutPayload, sanitizeLines } from '../../core/layout.js';
import { currentLayoutPayload } from '../../core/project/meta/projectMeta.js';
import { dataUrlOfBlob } from '../../core/project/store/imageBlobs.js';
import { PROJECT_ACTION } from '../../worker/messages.js';
import { redrawSharedBlank } from '../../core/image/blankImage.js';
import { sha256Hex } from './host/store.js';
import { blobOfDataUrl, isDataUrl } from '../../core/project/store/thumbBlobs.js';
import { guardedFetch } from '../fetchGuard.js';
import { readBlobCapped } from '../cappedBody.js';

const dataUrlBytes = async (url) => {
  if (!url) return null;
  const blob = isDataUrl(url) ? blobOfDataUrl(url) : await readBlobCapped(await guardedFetch(url));
  return { bytes: new Uint8Array(await blob.arrayBuffer()), ext: (blob.type.split('/')[1] || 'png').replace('jpeg', 'jpg') };
};

// The original's SHA-256 rides the shared record, as a server's does (desktop pairEntryOf): without it a guest
// could not tell its picture stayed, and every host edit reloaded the picture, appear animation and all (user report).
const withHash = async (record, original) => (original ? { ...record, originalHash: await sha256Hex(original.bytes) } : record);

const recordOf = (meta, w, h) => ({
  id: String(meta.id), name: meta.name || 'Untitled', createdAt: meta.createdAt || Date.now(),
  updatedAt: meta.updatedAt || Date.now(), version: 0, hasImage: !!meta.hasImage, imageW: w, imageH: h,
  color: meta.color || '', description: meta.description || '', keywords: meta.keywords || [],
  blankColor: meta.blank ? (meta.blankColor || '') : '',
});

// The entry for a local project id; the open one is read off the editor as it stands.
export const entryOf = async (app, id) => {
  const store = app.storage.store;
  const meta = store.getMeta(id);
  if (!meta) return null;
  if (id === app.activeProjectId) {
    const original = await dataUrlBytes(app.imageDataUrl);
    return { record: await withHash(recordOf(meta, app.canvas.width, app.canvas.height), original), layout: currentLayoutPayload(app),
      files: original ? { original } : {} };
  }
  const proj = store.get(id);
  const layout = proj?.payload?.layout || {};
  const image = proj?.payload?.image ? await store.resolveImage(id, proj.payload.image, false) : null;
  const original = await dataUrlBytes(image);
  const w = layout.imageWidth || meta.imageW || 0;
  const h = layout.imageHeight || meta.imageH || 0;
  return {
    record: await withHash(recordOf(meta, w, h), original),
    layout: buildLayoutPayload({ ...layout, imageWidth: w, imageHeight: h, lines: layout.lines || [] }),
    files: original ? { original } : {},
  };
};

// A guest's layout is a peer's bytes: the export subset alone, its lines through the whitelist; null for
// anything but an object.
const guestLayout = (layout) => {
  if (!layout || typeof layout !== 'object' || Array.isArray(layout)) return null;
  const out = {};
  for (const [k, v] of Object.entries(buildLayoutPayload(layout))) if (v !== undefined) out[k] = v;
  if ('lines' in out) out.lines = sanitizeLines(out.lines);
  return out;
};

// Writes through to the local store; every write a guest made on a project the editor is not on.
export const storeBacking = (app) => {
  const store = app.storage.store;
  const notOpen = (id) => id !== app.activeProjectId;
  const changed = (id) => { try { app.tabs?.projectsChanged({ id, action: PROJECT_ACTION.UPDATED }); } catch { /* no tabs */ } };
  const write = (rec, layout, image) => {
    const prev = store.get(rec.id);
    const meta = { ...(store.getMeta(rec.id) || { id: rec.id, createdAt: rec.createdAt }), name: rec.name,
      color: rec.color || '', hasImage: !!rec.hasImage, imageW: rec.imageW, imageH: rec.imageH };
    const payload = { ...(prev?.payload || {}) };
    if (layout) payload.layout = { ...(payload.layout || {}), ...layout, imageBaseName: rec.name };
    if (image !== undefined) payload.image = image;
    store.upsert(meta, payload);
    changed(rec.id);
  };
  return {
    newId: () => store.createId(),
    created: (rec, layout) => write(rec, guestLayout(layout) || {}),
    updated: (rec, layout) => { if (notOpen(rec.id)) write(rec, guestLayout(layout)); },
    fileWritten: async (rec, kind, bytes, ext) => {
      if (kind !== 'original' || !notOpen(rec.id)) return;
      const type = ext === 'jpg' ? 'image/jpeg' : `image/${ext}`;
      const image = await dataUrlOfBlob(new Blob([bytes], { type }));
      // The read took a turn: a rename that landed meanwhile keeps its words; a project removed or opened is left alone.
      const now = store.getMeta(rec.id);
      if (now && notOpen(rec.id)) write({ ...rec, name: now.name ?? rec.name, color: now.color ?? rec.color }, null, image);
    },
    blankRecoloured: (rec, put) => { redrawSharedBlank(app, rec, put).catch(() => {}); },
  };
};
