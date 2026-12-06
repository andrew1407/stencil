// A picture saved as a NEW project (llm-chat.md §14): a fresh row from its bytes alone, locally or on
// a server or paired host, opened where it was saved when asked.
import type { ProjectTransferController } from '../transferController.js';

export interface SavePictureCall {
  /** A base64 data: URL of the picture's bytes. */
  dataUrl: string;
  name: string;
  description?: string;
  width?: number;
  height?: number;
  /** A live server's or the paired host's address; null saves in this browser. */
  address?: string | null;
  open?: boolean;
}

/** The names a new project at `address` must not take; a server that cannot list gives []. */
export declare const pictureNames: (c: ProjectTransferController, address?: string | null) => Promise<string[]>;
/** Resolves to the new local id, or the server project's remote id. */
export declare const savePicture: (c: ProjectTransferController, call: SavePictureCall) => Promise<string>;
