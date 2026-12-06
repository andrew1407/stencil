// Shapes for llm/client.js — the §6 wire mappings: one chat() over the four wires,
// messages in the stencil-server DTO shape. The module is byte-pinned with
// browser-extension/src/llm/client.js (browser-extension/tests/portParity.test.js); this file is not.
import type { LlmProvider, LlmSettings } from './settings.js';
export { LlmError, sanitizeProviderText } from './http.js';

/** One image attachment, already base64 (no data: prefix). */
export interface ChatImage { mediaType: string; data: string; }

export interface ChatMessage {
  role: 'user' | 'assistant';
  text: string;
  images?: ChatImage[];
}

/** A reply with its §6.6 pictures; `dropped` counts the image parts that failed the replyImages caps. */
export interface ChatReply { text: string; images: ChatImage[]; dropped: number; }

export interface LlmClient {
  /** `signal` cancels the in-flight request; aborts surface as the runtime's AbortError. */
  chat(turn: { system: string; messages: ChatMessage[]; signal?: AbortSignal }): Promise<string>;
  chatReply(turn: { system: string; messages: ChatMessage[]; signal?: AbortSignal }): Promise<ChatReply>;
}

/** NEVER a rejection: failures come back as { ok: false, detail }. */
export interface ProbeResult {
  ok: boolean;
  provider: LlmProvider | undefined;
  url: string;
  model: string;
  detail: string;
}

export interface ClientOptions {
  fetchImpl?: typeof fetch;
  /** Resolves the stencil-server bearer token; sync or async. */
  getToken?: (serverUrl: string) => string | Promise<string>;
  timeoutMs?: number;
}

/** 'none' is the off state, then providers.json displayNames. */
export declare const PROVIDER_LABELS: Record<string, string>;
/** The disabled error's text when no anthropic session key is held. */
export declare const NO_KEY_TEXT: string;
export declare const createLlmClient: (opts?: { settings?: Partial<LlmSettings> } & Omit<ClientOptions, 'timeoutMs'>) => LlmClient;
/** Best-effort model suggestions; never throws, failures resolve []. */
export declare const listModels: (settings: Partial<LlmSettings> | null | undefined, opts?: ClientOptions) => Promise<string[]>;
export declare const providerUrl: (settings: Partial<LlmSettings> | null | undefined) => string;
export declare const probeProvider: (settings: Partial<LlmSettings> | null | undefined, opts?: ClientOptions) => Promise<ProbeResult>;
