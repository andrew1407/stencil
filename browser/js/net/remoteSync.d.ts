// The server calls the editor's link needs beyond its connection (browser ↔ collaboration server):
// the capped upload reply, and a DELETE over the saved credential. The link's own flows are
// core/remote/link.js.
import type { ConnectionManager } from './connectionManager.js';

/** Falls back to a direct authenticated DELETE with the saved token when the live connection is gone. */
export declare const deleteRemoteProject: (connMgr: ConnectionManager | null | undefined, serverUrl: string, id: string) => Promise<void>;

/** The JSON reply of a putFile upload under the small reply cap, or null when it carries none. */
export declare const readUploadReply: (resp: Response) => Promise<Record<string, unknown> | null>;
