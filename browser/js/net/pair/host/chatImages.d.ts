// The pictures of a host's shared chat (contracts/pair §6c), by random id, within caps.maxChatImageStore.
export declare class ChatImageStore {
  constructor(opts?: { caps?: { maxChatImageBytes?: number; maxChatImageStore?: number } });
  readonly size: number;
  readonly bytes: number;
  /** A new id; the picture is held only when its type is one of chat.imageTypes and it fits caps.maxChatImageBytes. */
  add(type: string, bytes: Uint8Array): string;
  get(id: string): { type: string; bytes: Uint8Array } | null;
  drop(id: string): void;
  /** Drops every picture none of `entries` names. */
  keepFor(entries: Iterable<{ images?: Array<{ id: string }> }>): void;
  clear(): void;
}
