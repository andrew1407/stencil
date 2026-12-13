// The §10 user-echo guard's reading of a conversation (llm-profiles.md).
/** One turn of a chat history, as the guard reads it. */
export interface EchoTurn { role?: string; text?: string; typed?: string; peer?: unknown; note?: boolean; restored?: boolean; card?: boolean; }
/** True when `value` stands in `text` as a whole word (common/fixtures/llm/userEcho). */
export declare const writtenAsWord: (text: unknown, value: unknown) => boolean;
/** A turn the user typed in this session: not a peer's, a surface note, a restored one or picked `ask` labels. */
export declare const typedByUser: (m: EchoTurn | null | undefined) => boolean;
/** True when a turn the user typed holds `url` as a whole word. */
export declare const urlEchoedByUser: (history: readonly EchoTurn[] | null | undefined, url: string) => boolean;
