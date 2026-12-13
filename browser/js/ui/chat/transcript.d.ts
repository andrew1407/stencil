import type { ChatRow } from './row/chatRowMenuModel.js';
import type { DrawingApp } from '../../core/drawingApp.js';
import type { ReplyPictureActions } from './row/pictureActions.js';

/** Clear history's click: a notice saying why a paired host's transcript stays, else the app's confirm; true once it cleared. */
export declare const confirmClearTranscript: (app: DrawingApp) => Promise<boolean>;

/** Within 40px of the bottom: where the transcript follows new rows. */
export declare const nearEnd: (transcript: Element) => boolean;
/** Keyed by row id, incremental; both surfaces call this on every log change. */
export declare const renderChatLog: (
  transcript: HTMLElement, log: readonly ChatRow[],
  hooks?: {
    onConfigure?: () => void;
    /** `from.card`: the answer is the picked options' labels, never text the user typed (§10 echo guard). */
    onAskSubmit?: (answer: string, row: ChatRow, from: { card: boolean }) => void;
    onRetry?: (text: string, from: { card: boolean }) => void;
    onReconnect?: (serverUrl: string) => void;
    /** A reply picture's Open & replace and Save a copy (llm-chat §14.1). */
    pictures?: ReplyPictureActions | null;
  },
) => void;

/** Pins to the bottom now and again as the entrance animations settle. */
export declare const stickToBottom: (transcript: HTMLElement) => void;

export declare const wireChatSuggestions: (transcript: HTMLElement, onPick: (prompt: string) => void) => void;
