// Shapes for popup/assistant/pictures/actions.js — what a reply picture's buttons and menu
// entries do (llm-chat.md §14.1–§14.2): the editor hand-off locally, project then original on a server.
import type { PictureDestination, PictureOrigin } from '../../../llm/replyPictures.js';
import type { ReplyPicture } from './view.js';

/** What an action reports: the name it landed under and where, for the notice. */
export interface PictureDone { name: string; where: string; projectId?: string; }

export declare const pictureHandoff: (picture: ReplyPicture, name: string, page?: string) => {
  dataUrl: string; name: string; page: { size: string }; source: ''; resource: ''; incognito: false;
};
/** Writes a picture's bytes to a file through chrome.downloads, else an <a download>. */
export declare const createDownloader: (deps?: {
  downloads?: { download(opts: { url: string; filename: string }): Promise<number>;
    onChanged?: { addListener(fn: (delta: any) => void): void; removeListener(fn: (delta: any) => void): void } };
  urlApi?: typeof URL; doc?: Document; ttlMs?: number;
}) => (picture: ReplyPicture, filename: string) => Promise<void>;
export declare const createPictureActions: (deps?: {
  ask?(msg: Record<string, unknown>): Promise<any>;
  getConnections?(): Array<{ url: string; token: string }>;
  getEditorTabId?(): number | null;
  serverNames?(url: string): string[];
  getPage?(): Promise<string>;
  openTab?(payload: Record<string, unknown>, opts?: { active?: boolean }): Promise<unknown>;
  fetchImpl?: typeof fetch;
  download?(picture: ReplyPicture, filename: string): Promise<void>;
}) => {
  saveTo(picture: ReplyPicture, origin: PictureOrigin | null, destination: PictureDestination, opts?: { open?: boolean }): Promise<PictureDone>;
  saveCopy(picture: ReplyPicture, origin: PictureOrigin | null): Promise<PictureDone>;
  openReplace(picture: ReplyPicture, origin: PictureOrigin | null): Promise<PictureDone>;
  /** §14.2 Download: the picture's bytes under §14.3's name and its type's extension. */
  download(picture: ReplyPicture, origin: PictureOrigin | null): Promise<PictureDone>;
};
