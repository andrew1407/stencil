import type { Browser } from 'playwright';

export interface PeerLook {
  picture: string;   // an absolute path to the PNG the host shares
  name: string;
  line: { points: { x: number; y: number }[]; color: string; thickness?: number };
  ask: string;
}
export type PeerAct = 'host' | 'viewer' | 'guest';
export interface BrowserPeer { done: Promise<void>; stop: () => Promise<void> }

export function startBrowserPeer(opts: {
  browser: Browser;
  dir: string;
  look: PeerLook;
  acts: PeerAct[];
  timeoutMs?: number;
}): Promise<BrowserPeer>;
