// The editor's server link over a resolved ServerConnection: create-on-server after a local
// create, version-guarded save-back, the result upload and the reload decision; a 409 rethrows
// flagged `conflict`.
import type { ConnectionManager } from '../../net/connectionManager.js';
import type { ServerConnection, ProjectEventMessage } from '../../net/serverConnection.js';
import type { RemoteLink } from './syncController.js';
import type { ProjectLayout } from '../project/store/projectsStore.js';

export declare const CONFLICT_MESSAGE: string;
/** ms after this editor's own save during which a project-event is taken for its echo. */
export declare const ECHO_WINDOW_MS: number;

/** Should a server `project-event` reload the active editor? Pure; shared with the desktop poll. */
export declare const shouldReloadFromEvent: (
  msg: ProjectEventMessage | null | undefined,
  link: RemoteLink | null | undefined,
  opts?: { now?: number; lastLocalSaveAt?: number; isDrawing?: boolean; connUrl?: string | null; echoWindowMs?: number },
) => boolean;

/** Throws a clear error when there is no live connection to `address`. */
export declare const requireConnection: (connMgr: ConnectionManager | null | undefined, address: string) => ServerConnection;

export interface RemoteImageBytes { bytes?: Uint8Array | null; ext?: string; w?: number; h?: number; }

/** A data-URL source reaches the server as '' — its bytes are the uploaded original. */
export declare const createRemoteProject: (
  conn: ServerConnection,
  opts?: { name?: string; source?: string; resource?: string; color?: string; description?: string;
    keywords?: string[]; blankColor?: string; expiresAt?: number } & RemoteImageBytes,
) => Promise<RemoteLink>;

export declare const saveRemoteProject: (
  conn: ServerConnection,
  link: RemoteLink,
  opts?: { name?: string; layout?: ProjectLayout } & RemoteImageBytes,
) => Promise<RemoteLink>;

/** Uploads the rendered result alone; the link moves only to the version this write produced. */
export declare const putRemoteResult: (
  conn: ServerConnection,
  link: RemoteLink,
  opts?: RemoteImageBytes,
) => Promise<RemoteLink>;
