// What a reply picture's buttons and its bubble's menu do (llm-chat.md §14): Open & replace, Save a
// copy at the open project's home, Save as project at a picked live destination.
import type { DrawingApp } from '../../../core/drawingApp.js';
import type { PictureDestination, PictureSource, ReplyPicture } from '../../../llm/generatedPictures.js';

export interface ReplyPictureActions {
  /** Locally, then each connected server, then a writable paired host. */
  destinations(): PictureDestination[];
  openReplace(pic: ReplyPicture): void;
  saveCopy(pic: ReplyPicture): Promise<void>;
  saveAs(pic: ReplyPicture, dest: PictureDestination, open?: boolean): Promise<void>;
  /** The bytes as they came, named by §14.3 with the type's extension (llm-chat §14.2). */
  download(pic: ReplyPicture): void;
}

export declare const pictureSource: (app: DrawingApp) => PictureSource;
export declare const liveDestinations: (app: DrawingApp) => PictureDestination[];
export declare const replyPictureActions: (app: DrawingApp) => ReplyPictureActions;
