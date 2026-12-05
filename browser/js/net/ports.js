// The network capabilities a DrawingApp is built over: the guarded fetch, the capped body reads, the
// deadline, the saved servers and the upload reply. index.js (the composition root) hands them to
// `new DrawingApp(viewPorts, netPorts)`, so core/ names no net/ module.
import { guardedFetch, fetchBlob } from './fetchGuard.js';
import { readBlobCapped } from './cappedBody.js';
import { timeoutSignal } from './abortable.js';
import { loadSavedServers } from './connectionStore.js';
import { readUploadReply } from './remoteSync.js';

export const netPorts = Object.freeze({
  guardedFetch, fetchBlob, readBlobCapped, timeoutSignal, loadSavedServers, readUploadReply,
});
