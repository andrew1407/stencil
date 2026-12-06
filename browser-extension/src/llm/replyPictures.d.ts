// Shapes for llm/replyPictures.js — the names, destinations and menu entries of a reply
// picture (llm-chat.md §14).

/** Where a picture is saved: the Stencil editor ('local') or a saved server connection. */
export interface PictureDestination { kind: 'local' | 'server'; label: string; url?: string; }
/** What the turn was about: its base name, and the server it lives on when it is a server project. */
export interface PictureOrigin { name: string; serverUrl?: string; }
/** A download entry (§14.2): the picture's bytes, a clip's bytes, or a clip's frame on screen. */
export interface PictureDownloadEntry { id: 'download' | 'downloadVideo' | 'downloadFrame'; label: string; icon: string; download: 'picture' | 'clip' | 'frame'; }
export interface PictureMenuEntry {
  id: 'save' | 'saveOpen';
  label: string;
  icon: string;
  open: boolean;
  /** Present with more than one live destination. */
  children?: PictureDestination[];
  destination?: PictureDestination;
}

export declare const REPLY_PICTURE_MAX_SIDE: number;
export declare const droppedPicturesText: (n: number) => string;
export declare const freeProjectName: (wanted: string, taken: (name: string) => boolean) => string;
export declare const generatedName: (origin: string | null | undefined) => string;
export declare const generatedDescription: (origin: string | null | undefined) => string;
export declare const uniqueGeneratedName: (origin: string | null | undefined, known?: string[]) => string;
export declare const pictureFileName: (name: string, mediaType: string) => string;
export declare const pictureDestinations: (connections?: Array<{ url: string }>) => PictureDestination[];
/** A downloaded file's name: `pictureFileName` with what a file system refuses replaced. */
export declare const downloadFileName: (name: string, mediaType: string) => string;
/** The downloads first (a clip's two, a picture's one), then the two saves. */
export declare const pictureMenuEntries: (destinations?: PictureDestination[], opts?: { clip?: boolean }) => Array<PictureDownloadEntry | PictureMenuEntry>;
export declare const copyDestination: (origin: PictureOrigin | null | undefined, connections?: Array<{ url: string }>) => PictureDestination;
