// Shapes for popup/assistant/turnRunner.js — one turn start to finish: drains the tray,
// posts the user's message, runs the controller behind the stop button, renders the result.
import type { Attachment, TurnResult } from '../../llm/chatController.js';

export interface TurnRunner {
  setBusy(busy: boolean): void;
  /** `preset` is an answer a §11 ask card submitted, or a turn sent again; `from.card`: it is the card's picked
   *  labels, never text the user typed (§10 echo guard). */
  send(preset?: string, requeue?: Attachment[], from?: { card?: boolean }): Promise<void>;
}

export declare function createTurnRunner(opts: {
  sendBtn: HTMLButtonElement;
  inputEl: HTMLTextAreaElement;
  view: unknown;
  tray: { pending: Attachment[]; renderTray(): void; syncClearBtn(): void };
  renderResult(result: TurnResult): void;
  /** Readies a finished turn before it renders; never rejects. */
  prepareResult?(result: TurnResult, attachments: Attachment[]): Promise<void>;
  state: {
    busy: boolean; turnAbort: AbortController | null; llmSettings: unknown;
    controller: { send(text: string, opts: { attachments: Attachment[]; signal?: AbortSignal; card?: boolean }): Promise<TurnResult> };
    wipeAfterTurn: boolean;
  };
}): TurnRunner;
