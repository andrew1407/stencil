import type { AskPreview, PlanAsk, VariantResult } from '../../../llm/plan/opPlan.js';
import type { Attachment } from '../../../llm/chat/controller.js';
import type { PictureDestination, ReplyPicture } from '../../../llm/generatedPictures.js';

/** One transcript row, as session.js's shared log stores it. */
export interface ChatRow {
  id: string | number;
  role: 'user' | 'assistant' | 'error';
  text: string;
  pending?: boolean;
  error?: boolean;
  retryText?: string | null;
  card?: boolean;
  reconnect?: string | null;
  attachments?: Attachment[];
  results?: VariantResult[];
  /** The reply's decoded pictures (llm-chat §14), never persisted. */
  pictures?: ReplyPicture[];
  ask?: PlanAsk | null;
  askPreviews?: AskPreview[];
}

export interface ChatRowMenuItem {
  id: 'copy' | 'insert' | 'resend' | 'save' | 'download';
  label: string;
  icon: string;
  /** A §14.2 save entry: where it saves, and whether it opens the saved project there. */
  dest?: PictureDestination;
  open?: boolean;
  /** A §14.2 download: the picture, a clip's video or its current frame. */
  what?: 'picture' | 'video' | 'frame';
  /** A §14.2 submenu of the live destinations. */
  items?: ChatRowMenuItem[];
}

/** A pictured reply leads with Download picture (a clip: Download video, Download current frame), then
 * Save image as project / and open (llm-chat §14.2, §14.6). */
export declare const pictureMenuItems: (destinations?: PictureDestination[], clip?: boolean) => ChatRowMenuItem[];
export declare const chatRowMenuItems: (row: ChatRow | null | undefined,
  opts?: { destinations?: PictureDestination[]; clip?: boolean }) => ChatRowMenuItem[];

/** The hover "…" trigger on a bubble corner; null when the row has no menu items. */
export declare const chatRowMenuButton: (row: ChatRow) => HTMLButtonElement | null;

export declare const CHAT_ROW_MENU_JUMP_GAP: number;

/** How far `btn` must rise to clear every jump pill it overlaps; 0 when none touch it. */
export declare const rowMenuLiftPx: (btn: DOMRect | null | undefined, pills?: readonly DOMRect[], gap?: number) => number;

export declare const rowMenuLiftFits: (row: DOMRect | null | undefined, btn: DOMRect | null | undefined, lift: number) => boolean;


export declare const selectionCoversRow: (rowEl: Element, win?: Window | null) => boolean;
