// The host's shared set as ProjectRecords with their version counters, layouts and files.

export interface ProjectRecord { id: string; name: string; version: number; createdAt?: number; updatedAt?: number; hasImage?: boolean; imageW?: number; imageH?: number; [k: string]: unknown; }
export interface StoredFile { bytes: Uint8Array; ext: string; }
export interface ShareEntry { record: Partial<ProjectRecord> & { id: string }; layout?: object | null; files?: Record<string, StoredFile>; }
/** Where accepted writes persist locally; every hook optional. */
export interface HostBacking {
  newId?: () => string;
  created?(record: ProjectRecord, layout: object | null): void;
  updated?(record: ProjectRecord, layout: object | null): void;
  fileWritten?(record: ProjectRecord, kind: string, bytes: Uint8Array, ext: string): void;
  /** A guest set a stored blank's new colour: the host redraws its picture and stores it through `write`. */
  blankRecoloured?(record: ProjectRecord, write: (bytes: Uint8Array, w: number, h: number) => Promise<unknown>): void;
}
export interface ProjectEvent { type: 'project-event'; event: 'created' | 'updated' | 'deleted'; project: Partial<ProjectRecord>; }

export declare const isFileKind: (kind: string) => boolean;
export declare const isFilestoreOnlyKind: (kind: string) => boolean;
/** An integer 0..`max` (default `caps.maxRecordSide`), a record's imageW/imageH (§6). */
export declare const isRecordSide: (v: unknown, max?: number) => boolean;
export declare const sha256Hex: (bytes: Uint8Array) => Promise<string>;
export declare class PairHostStore {
  constructor(opts?: { backing?: HostBacking; now?: () => number; newId?: () => string; caps?: { maxGuestProjects?: number; maxGuestBytes?: number; maxRecordBytes?: number; maxChatChars?: number } });
  readonly ids: string[];
  /** Bytes the guests' writes hold now (records and layouts as JSON, and files). */
  readonly chargedBytes: number;
  /** pair.json's caps with this store's overrides. */
  readonly caps: Record<string, number>;
  onEvent(cb: (e: ProjectEvent) => void): () => void;
  has(id: string): boolean;
  /** An id already shared keeps its entry and version; null, sharing nothing, for a record over caps.maxRecordBytes. */
  share(entry: ShareEntry): ProjectRecord | null;
  /** Announced to guests as `deleted`; false when it was not shared. */
  unshare(id: string): boolean;
  list(): ProjectRecord[];
  get(id: string): { project: ProjectRecord; layout: object | null } | null;
  /** The record alone, with no copy of the layout; null when not shared. */
  project(id: string): ProjectRecord | null;
  /** -1 when not shared. */
  version(id: string): number;
  /** `guest` charges the write to caps.maxGuestProjects / maxGuestBytes; 'full' past either, 'bad' for a field of the wrong type or a record over caps.maxRecordBytes. */
  create(body: Record<string, unknown>, opts?: { guest?: boolean }): { record?: ProjectRecord; error?: 'full' | 'bad' };
  update(id: string, patch: Record<string, unknown>, opts?: { guest?: boolean }): { record?: ProjectRecord; error?: 'notFound' | 'conflict' | 'full' | 'bad' };
  putFile(id: string, kind: string, bytes: Uint8Array, opts?: { ext?: string; w?: number; h?: number; guest?: boolean }): Promise<{ written?: { path: string; w: number; h: number; originalHash?: string }; error?: 'notFound' | 'full' }>;
  getFile(id: string, kind: string): { file?: StoredFile; error?: 'notFound' | 'noFile' };
  deleteFile(id: string, kind: string): { error?: 'notFound' };
}
