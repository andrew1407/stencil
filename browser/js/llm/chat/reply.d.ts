// Shapes for llm/chat/reply.js — what the user reads when a turn lands or fails (§6.3): the
// reply plus its warnings, and the table that maps a failed turn to a kind, a text and a card.
// Pure; the DOM decisions live in the views.
import type { LlmSettings } from '../settings.js';
import type { TurnResult } from './controller.js';
import type { ChatTurnResult } from './session.js';

export type ChatErrorKind = 'abort' | 'busy' | 'refusal' | 'notice' | 'expired' | 'unreachable' | 'error';

export interface ChatErrorDescription {
  kind: ChatErrorKind;
  text: string;
  /** Present for 'expired': the collaboration server that refused the token. */
  serverUrl?: string;
}

/** The reply plus any warnings appended in parentheses (contract §1), then the dropped-pictures line. */
export declare const replyWithWarnings: (entry: (Pick<TurnResult, 'reply' | 'warnings'> & Partial<Pick<TurnResult, 'pictureNote'>>) | null | undefined) => string;
export declare const EMPTY_REPLY_TEXT: string;
export declare const settledReplyText: (entry: (Pick<TurnResult, 'reply' | 'warnings'> & Partial<Pick<TurnResult, 'pictures'>>) | null | undefined) => string;
/** "Couldn't reach <provider> at <host> (<why>)", or the endpoint's own words when it answered. */
export declare const unreachableText: (settings: Partial<LlmSettings> | null | undefined, err: unknown) => string;
/** Map a failed turn to what the user sees; pure — the DOM decisions live in the views. */
export declare const describeChatError: (err: unknown, settings: Partial<LlmSettings> | null | undefined) => ChatErrorDescription;

/** A notification balloon for a turn that landed while the surface was closed. */
export interface TurnToast { text: string; type: 'ok' | 'fail' | 'info'; }

export declare const CHAT_TOAST_CHARS: number;
export declare const SPOKEN_ECHO_CHARS: number;
export declare const truncateForToast: (text: string, max?: number) => string;
/** A spoken prompt's opening words, on one line, for the "Sent" balloon. */
export declare const spokenEcho: (text: unknown) => string;
/** The balloon a landed turn deserves, or null when nothing should be said (an abort). */
export declare const closedTurnToast: (res: ChatTurnResult | null | undefined) => TurnToast | null;
