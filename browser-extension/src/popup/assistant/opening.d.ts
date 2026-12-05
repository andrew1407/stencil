// Shapes for popup/assistant/opening.js — the assistant's §8 open ops: a listed image or a URL
// handed to the editor, into the current editor tab where `openHere` lands it.

export declare function createOpening(deps: {
  getPageUrl(): string;
  openHere(entry: unknown, opts: { incognito: boolean; crop: unknown; page: string }): Promise<boolean | void> | boolean;
  cachedSettings(): Promise<{ page?: unknown }>;
}): {
  /** Opens one listing entry; resolves the warnings the plan's edits produced. */
  openImage(action: Record<string, unknown>, entry: Record<string, unknown>): Promise<string[]>;
  /** Opens an http(s) image URL the plan named. */
  openUrlImage(action: { url: string; incognito?: boolean }): Promise<void>;
};
