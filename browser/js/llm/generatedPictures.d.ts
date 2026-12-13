// Shapes for llm/generatedPictures.js — a reply's pictures in the chat (llm-chat.md §14): the decode,
// the dropped line, the §14.3 names and the §14.2 destinations.
import type { ChatImage } from './client.js';

/** A decoded reply picture or clip (a GIF, MP4 or WebM, §14.6) as the bubble draws it; never persisted, never replayed. */
export interface ReplyPicture { dataUrl: string; mediaType: string; width: number; height: number; }

export interface PictureSource { project?: string; base?: string; }

export interface PictureDestination { kind: 'local' | 'server' | 'host'; address: string | null; label: string; }

export declare const GENERATED_IMAGE: string;
/** '' for none, else the one warning line, pluralised. */
export declare const droppedPicturesNote: (n: number) => string;
/** `maxSide` (default replyImages.maxSide) lets a GIF's measure refuse an oversize screen before any decode. */
export declare const measureReplyPicture: (img: ChatImage, maxSide?: number) => Promise<{ width: number; height: number }>;
export declare const settleReplyPictures: (images?: ChatImage[],
  measure?: (img: ChatImage, maxSide?: number) => Promise<{ width: number; height: number }>, maxSide?: number) =>
  Promise<{ pictures: ReplyPicture[]; dropped: number }>;
/** §14.2 Download's extension for a media type: png, jpg, webp, gif, mp4, webm; png for any other. */
export declare const pictureExtension: (mediaType: string) => string;
export declare const generatedName: (from?: PictureSource) => string;
export declare const generatedDescription: (from?: PictureSource) => string;
export declare const freeGeneratedName: (wanted: string, names?: string[]) => string;
export declare const LOCAL_DESTINATION: Readonly<PictureDestination>;
export declare const pictureDestinations: (live?: { servers?: string[]; host?: { address: string; name?: string } | null }) =>
  PictureDestination[];
export declare const homeDestination: (destinations: PictureDestination[], address?: string | null) => PictureDestination;
export declare const savedPictureNotice: (name: string, dest: PictureDestination, open?: boolean) => string;
