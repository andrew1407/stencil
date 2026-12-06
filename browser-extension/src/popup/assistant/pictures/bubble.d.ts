// Shapes for popup/assistant/pictures/bubble.js — a pictured reply in the transcript: its
// origin (llm-chat.md §14.3), its pictures and clips, its menu's downloads and saves (§14.2) and a notice per action.
import type { MsgMenuLead } from '../../../lib/chat/msgMenu.js';
import type { PictureOrigin } from '../../../llm/replyPictures.js';
import type { ReplyPicture } from './view.js';

export declare const turnOrigin: (attachments?: Array<{ index?: number; name?: string }>, result?: unknown,
  listing?: Array<{ name?: string; shared?: boolean; serverUrl?: string }>) => Required<PictureOrigin>;
export declare const createPictureBubbles: (deps: {
  view: { addCard(icon: string, text: string, ok: boolean, ttl?: number): void; addWarn(text: string): void;
    msgMeta: WeakMap<Element, Record<string, unknown>> | Map<Element, Record<string, unknown>> };
  actions: ReturnType<typeof import('./actions.js').createPictureActions>;
  getConnections?(): Array<{ url: string; token: string }>;
  append?: typeof import('./view.js').appendPictures;
}) => {
  show(bubble: Element, result: { pictures?: ReplyPicture[]; origin?: PictureOrigin; dropped?: number }): void;
  menuLead(target: { pictures?: ReplyPicture[]; origin?: PictureOrigin | null; clicked?: Element | null }): MsgMenuLead[];
  /** Stops every mounted clip and gives back its media. */
  dispose(): void;
};
