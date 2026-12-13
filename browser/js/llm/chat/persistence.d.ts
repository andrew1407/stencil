// Opt-in per-project chat persistence (llm-contract.md §12): glues the shared conversation
// to the IndexedDB chat store and, for server-linked projects, the server's `chat` file
// kind. OFF until the user opts in; temporary/incognito editors NEVER persist. Changes
// snapshot synchronously, keyed by the active project id at that instant.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { ChatStore } from './store.js';
import type { LlmSettings } from '../settings.js';

/** A saved chat's home: a local project id, or a server project's `chat` file. */
export interface ChatLocation {
  id?: string | null;
  conn?: { fetchFile(id: string, kind: string): Promise<Blob>; putFile(id: string, kind: string, body: unknown, opts?: object): Promise<unknown> } | null;
  remoteId?: string | null;
}

export interface ChatPersistence {
  /** Swap the conversation to project `id` (null = a fresh temporary/blank editor); a turn in flight is stopped
   *  unless the plan itself opened the project. */
  projectOpened(id: string | null): Promise<void>;
  /** While a pairing's shared chat shows (contracts/pair §6c): the log is neither saved nor swapped, and the rows it
   *  added are never saved. Released with another project open, that project's saved chat comes back where chats are
   *  saved — true when it did. */
  hold(on: boolean): boolean;
  /** Whether chats are saved now: only then does `projectOpened` swap a project's own chat in. */
  saving(): boolean;
  /** Stored chats go with their projects regardless of the toggle. */
  projectRemoved(id: string): Promise<void>;
  allProjectsCleared(): Promise<void>;
  /** A whole-project copy takes its source's saved chat along; false when there was none. */
  projectCopied(from: ChatLocation, to: ChatLocation): Promise<boolean>;
  /** Test seam: resolves when every snapshot filed so far has been written. */
  flush(): Promise<void>;
}

export interface ChatPersistenceOptions {
  app: DrawingApp;
  store?: ChatStore;
  getSettings?: () => Pick<LlmSettings, 'saveChats'>;
  now?: () => number;
}

export declare const createChatPersistence: (opts: ChatPersistenceOptions) => ChatPersistence;
/** Entry-point wiring: lands on `app.chatPersistence` and restores the boot project's chat. */
export declare const wireChatPersistence: (app: DrawingApp, opts?: Omit<ChatPersistenceOptions, 'app'>) => ChatPersistence;
