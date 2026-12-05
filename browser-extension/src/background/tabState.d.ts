// Shapes for background/tabState.js — per-tab probe state, plus the in-memory pins
// snapshot the CTX handler relabels the menu from (must be synchronous, see pins.js).

/** What the ctxTarget probe last resolved under the cursor for one tab. */
export interface TargetRecord {
  url?: string;
  imgUrl?: string;
  video?: boolean;
  poster?: string;
  videoUrl?: string;
}

/** The last right-clicked <video> for one tab, so the click handler can recapture it. */
export interface VideoRecord {
  frameId?: number | null;
  point?: { x: number; y: number } | null;
  rect?: { x: number; y: number; width: number; height: number } | null;
  dpr?: number;
  posterShown?: boolean;
}

/** One entry of the pinned-images store (lib/prefs/pins.js). */
export interface PinEntry {
  source: string;
  site: string;
  resource: string;
  name: string;
  kind: string;
  t: number;
  color?: string;
  keywords?: string[];
}

export declare const lastTargetByTab: Map<number, TargetRecord | null>;
export declare const lastVideoByTab: Map<number, VideoRecord | null>;
export declare const lastPosterByTab: Map<number, string>;
/** Kept fresh from storage; read synchronously to beat the native menu appearing. */
export declare const pinsCache: PinEntry[];
/** False until the first storage read (or a change event) has filled `pinsCache`. */
export declare const pinsLoaded: boolean;
/** Settles once that first read lands. */
export declare const pinsReady: Promise<void>;
/** What one probe resolved, as the click handlers read it back. */
export interface ProbeRecord { target: TargetRecord | null; video: VideoRecord | null; poster: string }
/** Record one probe in the maps and mirror it into storage.session. */
export declare function recordProbe(tabId: number, rec: Partial<ProbeRecord>): void;
/** The tab's last probe: the maps, else what a sleeping worker left in storage.session. */
export declare function probeFor(tabId: number | null | undefined): Promise<ProbeRecord>;
