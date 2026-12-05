import { normalizeUrl } from '../core/connection/urlRules.js';
import { loadSavedServers } from './connectionStore.js';
import { ServerConnection } from './serverConnection.js';
import { MAX_ERROR_BYTES, readJsonCapped } from './cappedBody.js';
// The server calls the editor's link needs beyond its connection: the upload reply read under the
// small cap, and a DELETE over the saved credential once the live connection is gone.

// The JSON reply of a `putFile` upload, read under the small reply cap; null when it carries none.
export const readUploadReply = async (resp) => {
  try { return await readJsonCapped(resp, MAX_ERROR_BYTES); } catch { return null; }
};

// Where this tab's live connection object is gone (dropped feed, cached listing), a
// throwaway ServerConnection over the saved credential issues the DELETE, so the request
// is built and bounded in one place instead of being re-derived here.
export const deleteRemoteProject = async (connMgr, serverUrl, id) => {
  const conn = typeof connMgr?.live === 'function' ? connMgr.live(serverUrl) : connMgr?.get(serverUrl);
  if (conn) { await conn.deleteProject(id); return; }
  const saved = loadSavedServers().find((s) => {
    try { return normalizeUrl(s.url) === normalizeUrl(serverUrl); } catch { return false; }
  });
  if (!saved) throw new Error(`not connected to ${serverUrl}`);
  const oneShot = new ServerConnection(serverUrl, { token: saved.token, kind: saved.kind || '' });
  try { await oneShot.deleteProject(id); }   // already-gone counts as removed
  finally { oneShot.close(); }
};

