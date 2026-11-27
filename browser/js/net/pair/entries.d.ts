// The host's local projects as share entries, and the backing that persists guests' writes.
import type { ShareEntry, HostBacking } from './host/store.js';

export declare const entryOf: (app: unknown, id: string) => Promise<ShareEntry | null>;
export declare const storeBacking: (app: unknown) => HostBacking;
