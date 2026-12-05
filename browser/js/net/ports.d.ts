// Shape of ports.js — the network capabilities index.js hands to `new DrawingApp(viewPorts, netPorts)`.
import type { guardedFetch, fetchBlob } from './fetchGuard.js';
import type { readBlobCapped } from './cappedBody.js';
import type { timeoutSignal } from './abortable.js';
import type { loadSavedServers } from './connectionStore.js';
import type { readUploadReply } from './remoteSync.js';

export interface NetPorts {
  readonly guardedFetch: typeof guardedFetch;
  readonly fetchBlob: typeof fetchBlob;
  readonly readBlobCapped: typeof readBlobCapped;
  readonly timeoutSignal: typeof timeoutSignal;
  readonly loadSavedServers: typeof loadSavedServers;
  readonly readUploadReply: typeof readUploadReply;
}

export declare const netPorts: NetPorts;
