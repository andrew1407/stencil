// The app's ONE assistant conversation (llm-contract.md §7): the chat panel and the
// context-menu chat are two views of the SAME conversation — one memoized controller per
// app, one visible transcript (rows are data; ui/chat/view.js owns the DOM), one turn in
// flight at a time. Nothing here touches the DOM.
import type { DrawingApp } from '../../core/drawingApp.js';
import type { LlmSettings } from '../settings.js';
import type { AskPreview, PlanAsk, VariantResult } from '../plan/opPlan.js';
import type { ChatController, ChatControllerOptions, PeerAttachment, PeerTurn, TurnRefusal, TurnResult } from './controller.js';
import type { ChatErrorDescription } from './reply.js';
import type { ReplyPicture } from '../generatedPictures.js';
export { uniqueProjectName, resolveProjectByName } from '../projectNames.js';
export { replyWithWarnings, EMPTY_REPLY_TEXT, settledReplyText, unreachableText, describeChatError, CHAT_TOAST_CHARS,
  SPOKEN_ECHO_CHARS, truncateForToast, spokenEcho, closedTurnToast } from './reply.js';
export type { TurnToast } from './reply.js';

/** What a transcript can show of a queued attachment (a video: its first frame). */
export interface AttachmentPreview { name: string; kind: 'image' | 'video'; dataUrl: string; }

/** One row of the shared transcript. `text` is model output — rendered with textContent only. */
export interface ChatRow {
  id: number;
  role: 'user' | 'assistant';
  text: string;
  /** The in-flight "…" assistant row. */
  pending?: boolean;
  error?: boolean;
  /** What a failed turn tried, for Retry / Resend. */
  retryText?: string;
  /** The turn's text is an ask card's picked labels, on its user row and on its failed reply: a Resend or Retry keeps it. */
  fromCard?: boolean;
  retryCard?: boolean;
  /** Render as the unreachable / expired card rather than a bubble. */
  card?: boolean;
  /** The server whose session expired — the card's Reconnect target — or null. */
  reconnect?: string | null;
  attachments?: AttachmentPreview[];
  results?: VariantResult[];
  /** The reply's pictures (llm-chat §14), in this tab's memory only. */
  pictures?: ReplyPicture[];
  ask?: PlanAsk | null;
  askPreviews?: AskPreview[];
}

/** runChatTurn's outcome — never thrown, so both surfaces render the same thing. */
export type ChatTurnResult =
  | { ok: true; text: string; entry: TurnResult; kind?: 'shared' }
  | ({ ok: false; error: unknown } & ChatErrorDescription);

export interface LoggedTurnHooks {
  settings?: LlmSettings;
  /** Receives the turn's AbortController (null without one) so a surface can offer Stop. */
  begin?: (abort: AbortController | null) => void;
  onResult?: (res: ChatTurnResult) => void;
  cleanup?: () => void;
  /** A paired guest's name: the user row is theirs, in a shared chat (contracts/pair §6c), and no Retry re-runs it. */
  by?: string;
  /** Why the turn may change nothing (a guest's turn: the ops it may run); defaults to the edit guard's reason. */
  refuseEdits?: string | TurnRefusal | PeerTurn;
  /** A paired guest's pictures: its turn's attachments, its user row showing each `thumb`. */
  attachments?: PeerAttachment[];
  /** The text is the labels of picked `ask` options, not typed: the §10 echo guard never reads it as the user's. */
  card?: boolean;
}

/** Created on FIRST USE (so it captures the frozen facade); `create` is a test seam. */
export declare const sharedChatController: (app: DrawingApp, opts?: { create?: (opts: ChatControllerOptions) => ChatController }) => ChatController;
/** The controller if one exists — never creates it. */
export declare const peekChatController: (app: DrawingApp) => ChatController | null;
export declare const forgetChatController: (app: DrawingApp) => boolean;

export declare const chatLog: () => ChatRow[];
/** Subscribe to every transcript change; returns the unsubscribe. */
export declare const onChatLog: (fn: (rows: ChatRow[]) => void) => () => void;
export declare const appendChatRow: (row: Omit<ChatRow, 'id'>) => ChatRow;
export declare const updateChatRow: (id: number, patch: Partial<ChatRow>) => ChatRow | undefined;
/** Drops one row and tells every view; false when no row has that id. */
export declare const removeChatRow: (id: number) => boolean;
export declare const clearChatLog: () => void;
/** THE clear-conversation path: controller state, the transcript, and the composer chips.
 *  Returns '' once cleared, else why not (a paired host's shared transcript is the host's to clear). */
export declare const clearSharedConversation: (app: DrawingApp) => string;
/** The question a clear asks, and the confirm's options (a danger confirm with the trash glyph). */
export declare const CLEAR_CHAT_QUESTION: string;
export declare const CLEAR_CHAT_CONFIRM: Readonly<{ title: string; danger: boolean; confirmIcon: string }>;
/** What a turned-down clear answers. */
export declare const CLEAR_CHAT_DECLINED: string;
/** A clear's whole flow: why it cannot run (before anything is asked), the app's confirm, the clear.
 *  Resolves '' once cleared, CLEAR_CHAT_DECLINED when turned down or when `mayClear` fails once answered, else why not. */
export declare const confirmClearConversation: (app: DrawingApp, mayClear?: () => boolean) => Promise<string>;
/** Test seam: drops the rows AND the subscribers. */
export declare const resetChatLog: () => void;
export declare const chatTurnInFlight: () => boolean;
/** A paired guest's turn is running (contracts/pair §6c): no surface began it, so `stopChatTurn` is its Stop. */
export declare const peerTurnInFlight: () => boolean;
/** Stops the running logged turn, whoever began it; false when none runs. */
export declare const stopChatTurn: () => boolean;
/** `fn()` as each logged turn ends; returns the unsubscribe. */
export declare const onChatTurnEnd: (fn: () => void) => () => void;

export declare const ATTACHMENT_CAP_NOTICE: string;
/** Queue Files onto the controller; resolves to how many landed. `onCapped` fires once per batch. */
export declare const queueAttachments: (
  controller: ChatController, files: Iterable<File>,
  onError?: (err: unknown, file: File) => void, onCapped?: (count: number) => void,
) => Promise<number>;
export declare const attachmentPreviews: (controller: ChatController | null | undefined) => AttachmentPreview[];
/** Re-queue a logged row's previews into an EMPTY queue, as analyze-images; returns how many. */
export declare const requeueRowAttachments: (controller: ChatController | null | undefined, attachments?: ReadonlyArray<Partial<AttachmentPreview>>) => number;

export declare const runChatTurn: (controller: ChatController, text: string, opts?: { signal?: AbortSignal; settings?: LlmSettings; refuseEdits?: string | TurnRefusal | PeerTurn; attachments?: PeerAttachment[]; card?: boolean }) => Promise<ChatTurnResult>;
/** Why this editor's own turns may change nothing right now ('' when they may). */
export declare const setChatEditGuard: (fn: (() => string) | null) => void;
/** While a paired host's shared chat shows, where this editor's turns go instead (contracts/pair §6c); null: its own assistant. */
export declare const setChatSendElsewhere: (fn: ((text: string, hooks: { onResult?: (res: ChatTurnResult) => void; cleanup?: () => void; controller?: ChatController }) => Promise<ChatTurnResult>) | null) => void;

/** One LOGGED turn: user row + pending row, Stop wiring, the outcome patched in; never throws.
 *  While another turn runs it logs nothing and resolves `kind: 'busy'`. */
export declare const runLoggedChatTurn: (controller: ChatController, text: string, hooks?: LoggedTurnHooks) => Promise<ChatTurnResult>;
