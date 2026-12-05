// What re-lists the projects modal from outside it: a connections change, another tab's project
// or peer news, and the one-time open when the page starts empty while a saved project waits.
import { subscribe, EVENTS } from '../../../eventBus/appBus.js';
import { getProjectsBackend } from '../../../core/project/store/projectsBackend.js';
import { forgetRemoteThumbs } from '../row/remoteThumb.js';

export function wireLiveRefresh({ app, store, mayRefresh, render, invalidateRemotes, setPeers,
  setIncognitoPeers, open }) {
  subscribe(EVENTS.connectionsChanged, () => {
    // The cached listing is stale; the next render re-fetches (never mid-drag or mid-removal).
    invalidateRemotes();
    forgetRemoteThumbs((url) => !!app.connections?.has?.(url));
    if (mayRefresh()) render();
  });

  // Never mid-drag or mid-removal — the deferred render shows the recorded state. A named project is
  // read again from IndexedDB, then its row re-rendered: a peer's thumbnail is in no local mirror.
  app.tabs.onProjectsChanged((detail) => {
    if (mayRefresh()) render();
    if (detail?.id == null) return;
    Promise.resolve(getProjectsBackend()?.refresh?.(detail.id)).then(() => { if (mayRefresh()) render(); });
  });
  app.tabs.onPeers(ids => {
    setPeers(ids || []);
    if (mayRefresh()) render();
  });
  app.tabs.onIncognitoPeers(list => {
    setIncognitoPeers(list || []);
    if (mayRefresh()) render();
  });

  // The projects the page OPENED with: one saved while the handshake settles is work in progress.
  const savedAtOpen = store.list().map((m) => m.id);
  app.tabs.whenReady().then(({ peers = [] }) => {
    const opening = !!app.pendingOpenProjectId || !!app.hasExternalLaunch;
    // open(null): the page opened it, not the toolbar icon, so it drops in from above.
    if (!opening && opensAtBoot(savedAtOpen, peers)) open(null);
  });
}

// An empty page offers the list while a saved project is open in no other tab; with every one
// already open elsewhere there is nothing to pick (user report).
export const opensAtBoot = (saved, openInTabs) => {
  const open = new Set(openInTabs.filter((id) => id != null).map(String));
  return saved.some((id) => !open.has(String(id)));
};
