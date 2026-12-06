// A reply's pictures in its bubble (llm-chat.md §14): below the text, in reply order, each with Open &
// replace and Save a copy; drawn from the decoded bytes the turn kept, never re-fetched.
import type { ReplyPicture } from '../../../llm/generatedPictures.js';
import type { ReplyPictureActions } from './pictureActions.js';
import type { ChatRow } from './chatRowMenuModel.js';

export declare const replyPicturesBox: (pictures: ReplyPicture[], actions?: ReplyPictureActions | null) => HTMLElement;
/** Built once per pictures array, right after `textEl`; removed when the row has none. */
export declare const syncReplyPictures: (el: Element, textEl: Element, row: ChatRow,
  actions?: ReplyPictureActions | null) => void;
/** The picture under `target`, else the row's first; null for a row without pictures. */
export declare const pictureAt: (row: ChatRow | null | undefined, target: EventTarget | null) => ReplyPicture | null;
/** Lets the row's clips go (their players and object URLs). */
export declare const releaseReplyPictures: (el: Element | null | undefined) => void;
export interface PictureHandle {
  pic: ReplyPicture;
  /** A clip (GIF, MP4, WebM): its actions take the current frame. */
  clip: boolean;
  /** The picture itself, or a clip's current frame as a PNG. */
  still: () => ReplyPicture;
}
/** What the bubble's menu acts on: the picture under `target`, else the first; null without pictures. */
export declare const pictureHandleAt: (row: ChatRow | null | undefined, target: EventTarget | null) => PictureHandle | null;
