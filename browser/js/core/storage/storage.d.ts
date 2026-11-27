// Window-side bridge over the DOM-free ProjectsStore for the ACTIVE project: builds the
// payload from live app state, reads payloads back into the DOM, and owns the
// temporary / incognito flags. save() is a no-op (with a throttled hint) in temp mode.
import type { DrawingApp } from '../drawingApp.js';
import type { ProjectsStore, ProjectPayload } from '../project/store/projectsStore.js';
import type { ThumbnailScheduler } from '../image/thumbnail.js';

export declare class Storage {
  constructor(app: DrawingApp);
  app: DrawingApp;
  store: ProjectsStore;
  /** What `store` reads and writes through: the IndexedDB backend, or plain localStorage. */
  backend: import('../project/store/projectsBackend.js').ProjectsBackend | import('../project/store/projectsBackend.js').StorageLike | null;
  /** Bumped per save, so only the newest save's commit confirmation acts. */
  commitSeq?: number;
  activeId: string | null;
  temporary: boolean;
  /** A deliberately unsaved editor: never persists, even once an image loads. */
  incognito: boolean;
  /** The trailing-window save; flush() forces one now. */
  saveSoon: { (): void; flush(): void };
  /** The idle-time thumbnail render each save() schedules; flush() renders it now. */
  thumbs: ThumbnailScheduler;
  /** Settles once the editor's image is a data URL again (a stored object URL read back). */
  imageReady: Promise<void>;
  /** viewOnly: only the zoom or scroll moved since the last save. */
  save(opts?: { viewOnly?: boolean }): void;
  /** The debounced cross-tab "this project changed" broadcast; a burst coalesces into one. */
  scheduleSyncBroadcast(): void;
  /** Re-read the active project after another tab saved it (light path when the image is unchanged). */
  syncActiveFromStorage(): void;
  showImageMissingBanner(show: boolean): void;
  /** Boot-time: migrate legacy keys + sweep expired projects; loads nothing. */
  restore(): void;
  loadProject(id: string): boolean;
  loadPayloadIntoApp(payload: ProjectPayload | null | undefined, opts?: { landing?: boolean }): void;
  /** `incognito` keeps the emptied editor incognito; `replacing`: a decoded picture takes the canvas at once. */
  newTemporary(opts?: { keepChat?: boolean; incognito?: boolean; replacing?: boolean }): void;
  /** A temp editor got its first image: allocate an id; the caller then save()s. */
  promoteTemporaryToProject(): string;
}
