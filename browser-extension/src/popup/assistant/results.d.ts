// Shapes for popup/assistant/results.js — renders a finished turn: executed-action cards,
// the §11 ask card, and the reply itself.
import type { TurnResult } from '../../llm/chatController.js';

export declare function createResults(opts: {
  view: unknown;
  getItems(): unknown[];
  state: { send(text: string, requeue?: unknown[], from?: { card?: boolean }): void };
  /** Draws a reply's §14 pictures under its bubble and the dropped-picture warning. */
  showPictures?(bubble: Element, result: TurnResult): void;
}): {
  renderResult(result: TurnResult): void;
};
