// Shapes for popup/assistant/pictures/view.js — a reply's pictures decoded, checked against
// replyImages.maxSide and drawn under its bubble with the two llm-chat.md §14.1 buttons.
import type { ChatImage } from '../../../llm/client.js';

/** A decoded picture the bubble draws; its bytes are the reply's own. A clip (§14.6) keeps its timeline. */
export interface ReplyPicture extends ChatImage { dataUrl: string; width: number; height: number;
  clip?: boolean; seconds?: number; delays?: number[]; }
/** A turn round as preparePictures leaves it. */
export interface PicturedRound { images?: ChatImage[]; pictures?: ReplyPicture[]; dropped?: number; continuation?: PicturedRound; }

export declare const preparePictures: <T extends PicturedRound>(result: T, opts?: {
  decode?: (img: { dataUrl: string }) => Promise<{ width: number; height: number }>;
  probe?: (clip: ChatImage) => Promise<import('./clipProbe.js').ClipProbe | null>;
  maxSide?: number;
}) => Promise<T>;
export declare const appendPictures: (bubble: Element, pictures: ReplyPicture[], opts: {
  onOpen(picture: ReplyPicture): void;
  onSave(picture: ReplyPicture): void;
  onClip?(picture: ReplyPicture, player: import('./clipPlayer.js').ClipPlayer): void;
  doc?: Document;
  makeMedia?: typeof import('./clipMedia.js').clipMedia;
}) => Element | null;
export declare const pictureAt: (pictures: ReplyPicture[], target: Element | null) => ReplyPicture | null;
