// Loading a picture into the editor: the decode under the size cap, then the session
// bookkeeping (project promotion, filename, provenance, server linkage); what the
// decoded image settles is settle.js. The newest load per editor wins.
import type { DrawingApp } from '../drawingApp.js';
import type { CodecLine } from '../line/linesCodec.js';
import type { WireCropRect } from '../layout.js';

/** A crop rect in rotated-original pixels, the app's internal spelling (a wire rect is layout.d.ts WireCropRect). */
export interface CropRectInput { x: number; y: number; width: number; height: number; }

/** The stored layout of a reopened server project or an adopted hand-off. */
export interface RemoteLayout {
  rotationQuarters?: number;
  mirrored?: boolean;
  imageTurn?: { degrees: number; dx: number; dy: number } | null;
  cropRect?: WireCropRect;
  lines?: Partial<CodecLine>[];
  [field: string]: unknown;
}

export interface LoadImageOptions {
  /** Swap the active project's image, keeping its identity, file link and server link. */
  replaceInPlace?: boolean;
  keepAnnotations?: boolean;
  rename?: boolean;
  /** Explicit project name (extension copy-numbering) instead of the filename base. */
  name?: string;
  source?: string | null;
  resource?: string | null;
  /** With remoteId: reopen an existing server project; alone: create on that server after load. */
  address?: string | null;
  remoteId?: string | null;
  version?: number;
  layout?: RemoteLayout | null;
  adoptLayout?: boolean;
  page?: string;
  landscape?: boolean;
  crop?: CropRectInput | null;
  noCrop?: boolean;
  blankColor?: string | null;
  fromFile?: boolean;
  keepZoom?: boolean;
  landing?: boolean;
  from?: { x: number; y: number } | Element | null;
  color?: string | null;
  keywords?: string[];
  /** A layout installed over the picture as its first undo step, before the first paint. */
  firstStep?: RemoteLayout | null;
}

/** What the first half worked out for settle.js. */
export interface LoadPlan {
  replaceInPlace: boolean;
  keptLines: Partial<CodecLine>[] | null;
  oldImageSource: string | null;
  oldImageResource: string | null;
  remoteCreateAddress: string | null;
  remoteLayout: RemoteLayout | null;
}

export declare const waitForImage: (app: DrawingApp, opts?: { timeoutMs?: number; previous?: unknown }) => Promise<void>;
export declare const loadImageFromFile: (app: DrawingApp, file: File, opts?: LoadImageOptions) => void;
/** True when loadOverCurrent would write over a server project's picture. */
/** True when the editor is a paired guest's on its host's project: a new picture leaves it (§6a). */
export declare const onHostAsGuest: (app: DrawingApp) => boolean;
export declare const replacesServerPicture: (app: DrawingApp) => boolean;
/** The sentence a replace question gains when the picture is a server project's, which its peers then see. */
export declare const SHARED_REPLACE_NOTE: string;
/** `question`, with SHARED_REPLACE_NOTE after it when replacesServerPicture(app) and no other `address` is chosen. */
export declare const replaceQuestion: (app: DrawingApp, question: string, opts?: { address?: string | null }) => string;
/** A picture laid over the open project: in place, the project's name kept, and uploaded when it is server-linked, else a plain load. */
export declare const loadOverCurrent: (app: DrawingApp, file: File, opts?: LoadImageOptions) => void;
