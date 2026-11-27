// Following the host's editor (contract §6a): the host leads, a guest follows.
import type { PairFocus } from './host/guests.js';
import type { PairSession } from './session.js';

export interface FollowHooks {
  session(): PairSession | null;
  activeId(): string | number | null;
  /** The guest has a picture or a project of its own open. */
  hasWork(): boolean;
  /** The id of the project the editor shows from `address`, or null. */
  linkedTo(address: string): string | null;
  share(id: string): Promise<void>;
  projectName(id: string): string;
  confirm(message: string, opts?: object): Promise<boolean>;
  open(meta: { serverUrl: string; id: string; name?: string }): Promise<void>;
  clear(): void;
  notify(text: string, kind?: string): void;
  /** An open that landed after its pairing ended drops what it made (§7). */
  late?(address: string): void;
}
/** A focus event's fields, validated; null when the event is not one. */
export declare const focusOf: (event: { projectId?: unknown; name?: unknown }) => PairFocus | null;
/** The host's setting, on unless turned off. */
export declare const readFollow: (storage?: Storage) => boolean;
export declare const writeFollow: (on: boolean, storage?: Storage) => void;
export declare class PairFollow {
  constructor(hooks: FollowHooks, opts?: { storage?: Storage });
  /** Setting it leads the guests at once. */
  on: boolean;
  /** As host: leads the guests to what the editor shows, sharing it first unless `share` is false. */
  lead(opts?: { share?: boolean }): void;
  /** As guest: follows the host's editor. */
  follow(f: PairFocus): Promise<void>;
  joined(): void;
  reset(): void;
}
