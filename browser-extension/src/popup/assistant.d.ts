// Shapes for popup/assistant.js — the panel's "Assistant" section (llm-contract.md §8),
// composed from popup/assistant/* around llm/chatController.js.
export declare const applyAssistantVisibility: (
  enabled: unknown, opts?: { section?: HTMLElement | null; button?: HTMLElement | null },
) => boolean;

export interface AssistantController {
  /** A hidden section is not a collapsed one; boots the section lazily on its first reveal. */
  handleToggle(collapsed: boolean): void;
  reveal(): void;
}

export declare function createAssistant(opts: {
  getItems(): unknown[];
  getTabId(): number | null;
  getPageUrl(): string;
  openHere?(entry: unknown, opts: unknown): unknown;
  pinImage(entry: unknown): unknown;
  unpinImage(entry: unknown): unknown;
  rescan(): unknown;
  setTheme(mode: string): unknown;
  setFilters(patch: unknown): unknown;
  setAccent(action: unknown): unknown;
  /** The saved server connections a reply picture may be saved to (llm-chat.md §14.2). */
  getConnections?(): Array<{ url: string; token: string }>;
  /** The editor tab this panel stands on, or null. */
  getEditorTabId?(): number | null;
  /** The project names already known on one server, for §14.3's free name. */
  serverNames?(url: string): string[];
}): AssistantController;
