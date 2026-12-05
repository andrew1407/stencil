// The editor's server link (RemoteLink) over a resolved ServerConnection: create-on-server after a
// local create, the version-guarded save-back, the result upload, and whether a peer's event
// reloads it. Each takes the connection it drives; a 409 rethrows flagged `conflict`.
import { wireSource } from '../project/store/projectSources.js';

// Shown when a save-back loses the last-writer-wins race (HTTP 409).
export const CONFLICT_MESSAGE =
  'This project was edited elsewhere — reload it from the server before saving again.';

// ms after our own save during which an event is taken for its echo.
export const ECHO_WINDOW_MS = 150;

// Only an "updated" event for THIS linked project with a newer version, not mid-stroke, and
// outside our own save's echo window. Shared by the browser feed and the desktop poll.
export const shouldReloadFromEvent = (msg, link, opts = {}) => {
  // version<=link.version is the real self-echo guard; echoWindowMs covers the brief race,
  // kept short so a peer's change right after our save is not mistaken for our echo.
  const { now = Date.now(), lastLocalSaveAt = 0, isDrawing = false, connUrl = null,
          echoWindowMs = ECHO_WINDOW_MS } = opts;
  if (!link || !msg || msg.type !== 'project-event' || msg.event !== 'updated') return false;
  const proj = msg.project;
  if (!proj || proj.id !== link.remoteId) return false;
  if (connUrl != null && connUrl !== link.address) return false;
  if (isDrawing) return false;
  const v = proj.version;
  if (typeof v !== 'number' || v <= (link.version || 0)) return false;
  if (now - lastLocalSaveAt < echoWindowMs) return false;
  return true;
};

// Throws when there is no live connection to that server.
export const requireConnection = (connMgr, address) => {
  if (!connMgr) throw new Error('No server connections — connect a server first');
  const conn = typeof connMgr.live === 'function' ? connMgr.live(address) : connMgr.get(address);
  if (conn) return conn;
  const state = connMgr.state?.(address);
  if (state === 'expired') throw new Error(`The session on "${address}" has expired — reconnect it with a new token`);
  if (state === 'connecting') throw new Error(`Still reconnecting to "${address}" — try again in a moment`);
  throw new Error(`Not connected to server "${address}" — connect it first`);
};

// A file write bumps the version by exactly one and answers none: the re-read is ours only at
// before + 1. A peer's save in between keeps `before`, so the next push 409s and merges it.
const versionAfterWrite = async (conn, id, before) => {
  try {
    const full = await conn.getProject(id);
    const v = full && full.project ? full.project.version : undefined;
    return typeof before === 'number' && v === before + 1 ? v : before;
  } catch {
    return before;
  }
};

// Returns the session link { address, remoteId, version } to persist on the editor.
// description / keywords / blankColor / expiresAt (epoch ms) ride only when set, as a copy sends them.
export const createRemoteProject = async (conn, { name, source, resource, color, description, keywords,
  blankColor, expiresAt, bytes, ext, w, h } = {}) => {
  const body = {
    name: name || 'Untitled',
    source: wireSource(source),
    resource: resource || '',
    color: color || '',
    hasImage: !!bytes,
  };
  if (description) body.description = description;
  if (Array.isArray(keywords) && keywords.length) body.keywords = keywords;
  if (blankColor) body.blankColor = blankColor;
  if (expiresAt > 0) body.expiresAt = expiresAt;
  const rec = await conn.createProject(body);
  let version = rec && rec.version != null ? rec.version : 0;
  if (bytes && bytes.length) {
    await conn.putFile(rec.id, 'original', bytes, { ext: ext || 'png', w: w || 0, h: h || 0 });
    version = await versionAfterWrite(conn, rec.id, version);
  }
  return { address: conn.url, remoteId: rec.id, version };
};

// The rendered result alone; the link comes back at the version this write produced, or unmoved.
export const putRemoteResult = async (conn, link, { bytes, ext, w, h } = {}) => {
  await conn.putFile(link.remoteId, 'result', bytes, { ext: ext || 'png', w: w || 0, h: h || 0 });
  return { ...link, version: await versionAfterWrite(conn, link.remoteId, link.version) };
};

// A 409 (lost LWW race) is rethrown with err.conflict === true.
export const saveRemoteProject = async (conn, link, { name, layout, bytes, ext, w, h } = {}) => {
  let rec;
  try {
    rec = await conn.updateProject(link.remoteId, { name, layout, version: link.version });
  } catch (err) {
    if (err && err.status === 409) {
      const e = new Error(CONFLICT_MESSAGE);
      e.conflict = true;
      throw e;
    }
    throw err;
  }
  let version = rec && rec.version != null ? rec.version : link.version;
  if (bytes && bytes.length) {
    await conn.putFile(link.remoteId, 'result', bytes, { ext: ext || 'png', w: w || 0, h: h || 0 });
    version = await versionAfterWrite(conn, link.remoteId, version);
  }
  return { ...link, version };
};
