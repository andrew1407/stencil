// The creed skin's pure rules (browser twins: js/ui/creed/rules.js, logo.js, js/ui/skin/rules.js).
type Stops = [string, number][];
type Range = [number, number];
/** A mote sheet: seeded discs in a seamless `tile` px square. */
export interface MoteSheet { tile: number; count: number; seed: number; r: Range; alpha: Range; blur: number }
/** A soft disc at (x, y), `r` px, at `alpha`. */
export interface Disc { x: number; y: number; r: number; alpha: number }
/** The page's simulated sea (field.js). */
export interface Field {
  count: number; seed: number; spread: number; depth: Range; eye: number; horizonShare: number; focalShare: number;
  speed: number; drift: number; slab: number; size: Range; alpha: Range; fadeFar: number; fadeNear: number;
  waves: { amp: number; kx: number; kz: number; hz: number }[];
  swell: { px: number; length: number; hz: number }; bob: { px: number; hz: number };
  softPx: number; softAlpha: number; colors: Stops; dprMax: number; sprites: number;
}
/** The skin's table, a byte copy of common/config/creed.json. */
export declare const CREED: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  motes: { color: string; drift: MoteSheet };
  field: Field;
  logo: { inner: string; crest: string[] };
  strings: { off: string; project: string; imageName: string };
} & Record<string, unknown>;
/** The crest mark for a 64-grid header svg; %1 is the accent its glow takes, %2 the crest. */
export declare const CREED_LOGO: { inner: string; crest: string[] };
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
export declare const round2: (v: number) => number;
/** `stops` read at t (0–1), as '#rrggbb'. */
export declare const colorAt: (stops: Stops, t: number) => string;
/** A stable 0–1 noise for index `i` under `salt`. */
export declare const noise: (i: number, salt: number) => number;
/** A sheet's discs, each near an edge repeated across it. */
export declare const sheetDiscs: (spec: MoteSheet) => Disc[];
/** A sheet as an SVG document in `color`. */
export declare const sheetSvg: (spec: MoteSheet, color?: string) => string;
/** An SVG document as a CSS `url("data:…")`. */
export declare const svgUrl: (svg: string) => string;
/** A sheet as a CSS `url("data:…")`. */
export declare const sheetUrl: (spec: MoteSheet, color?: string) => string;
/** The crest's shapes as SVG paths. */
export declare const CREST_PATHS: string;
/** `art` with its accent slot (%1) and crest (%2) filled; Blue without an accent. */
export declare const creedLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon: the whole crest mark in `hex`. */
export declare const creedFavicon: (hex: string | null | undefined) => string;
