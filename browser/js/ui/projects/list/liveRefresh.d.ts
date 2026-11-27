import type { DrawingApp } from '../../../core/drawingApp.js';

/** Out-of-band re-lists: connections, peer news, and the one-time open on an empty page. */
export declare function wireLiveRefresh(deps: {
  app: DrawingApp;
  store: object;
  mayRefresh: () => boolean;
  render: () => void;
  invalidateRemotes: () => void;
  setPeers: (ids: string[]) => void;
  setIncognitoPeers: (list: object[]) => void;
  open: (from: HTMLElement | null) => void;
}): void;

/** True when a saved project (`saved`, its ids) is open in none of the tabs (`openInTabs`, the roster's ids). */
export declare const opensAtBoot: (saved: readonly (string | number)[], openInTabs: readonly (string | null)[]) => boolean;
