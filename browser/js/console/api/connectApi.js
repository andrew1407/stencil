import { publishIncognitoToServer } from '../../core/launch/incognitoFlow.js';
import { isPairAddress, normalizeUrl, pairRefusal } from '../../core/connection/urlRules.js';
// ── window.stencil's server connections ──────────────────────────────────────
// Thin passes to the session's ConnectionManager (net/connectionManager.js) and to the
// app's own move/copy paths. The manager itself is built once, in stencilApi.js.
export const createConnectApi = ({ app, connMgr }) => {
  let stencil;   // the frozen facade, handed over by setFacade after the guard

  const api = {
    async connect(urlOrUrls) { await connMgr.connect(urlOrUrls); return stencil; },
    // Close one connection by URL, or (no arg) the most recently opened one.
    disconnect(url) {
      if (url != null && isPairAddress(normalizeUrl(url))) throw pairRefusal(normalizeUrl(url));   // the pairing's to end
      connMgr.disconnect(url);
      return stencil;
    },
    // Re-establish the last connected set (re-validates/re-issues tokens).
    async reconnect() { await connMgr.reconnect(); return stencil; },
    // Read-only list of connected server URLs.
    get connections() { return connMgr.urls; },
    // Aggregated remote projects across every connection (each tagged remote:true
    // with its serverUrl). Resolves to an array of metadata records.
    serverProjects() { return connMgr.remoteProjects(); },
    // Move/copy a SERVER project (a record from serverProjects(), shape { serverUrl, id, … })
    // to local storage, or copy it into an incognito session (opts.newTab opens a new tab).
    moveServerProjectToLocal(meta) { return app.projectTransfer.moveProjectToLocal(meta); },
    copyServerProjectToLocal(meta, opts = {}) { return app.projectTransfer.copyServerProjectToLocal(meta, opts); },
    copyServerProjectToIncognito(meta, opts = {}) { return app.projectTransfer.copyServerProjectToIncognito(meta, opts); },
    // Publish the current incognito session to a server (becomes a normal server project).
    publishIncognito(address) { return publishIncognitoToServer(app, address); },
  };

  return { api, setFacade: (f) => { stencil = f; } };
};
