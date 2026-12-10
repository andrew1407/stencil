// The playstencil skin's pure rules (browser twins: js/ui/playstencil/rules.js, logo.js, js/ui/skin/rules.js).
type Range = [number, number];
/** One travelling sine on a ribbon's centre line: `amp` of the height, `k` cycles a width, `hz` cycles a second. */
export interface WaveTerm { amp: number; k: number; hz: number; phase: number }
/** A ribbon of `strands` crossing lines round its centre line. */
export interface Ribbon {
  strands: number; yShare: number; alpha: number; width: number; waves: WaveTerm[]; spreadShare: Range;
  spread: { k: number; hz: number; phase: number }; twist: { k: number; hz: number; turns: number };
  glow: { widthShare: number; alpha: number };
}
export interface SparkleSpec { count: number; seed: number; r: Range; alpha: Range; hz: Range; spreadShare: number; drift: number }
export interface WaveSpec { steps: number; dprMax: number; ribbons: Ribbon[]; sparkles: SparkleSpec }
/** A sparkle's seed: its place across the width, its offset round the ribbon, its size and twinkle. */
export interface SparkleSeed { u: number; dy: number; r: number; hz: number; phase: number }
/** A sparkle posed on a window, in px. */
export interface Sparkle { x: number; y: number; r: number; alpha: number }
/** The skin's table, a byte copy of common/config/playstencil.json. */
export declare const PLAYSTENCIL: {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  pale: { floor: number; spread: number };
  wave: WaveSpec;
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string };
} & Record<string, unknown>;
export declare const round2: (v: number) => number;
/** The notice the word shows when it takes the skin off. */
export declare const OFF_TOAST: string;
export declare const WAVE: WaveSpec;
/** The colour the page is grounded in: the accent hex lower-cased, null for junk. */
export declare const groundHex: (hex: string | null | undefined) => string | null;
/** White or a near-white: every channel at the floor or more, all close together. */
export declare const isPale: (hex: string | null | undefined, spec?: { floor: number; spread: number }) => boolean;
/** A ribbon's centre line at `u` (0–1 across) and `t` s, as a share of the height. */
export declare const centreAt: (ribbon: Ribbon, u: number, t: number) => number;
/** How far a ribbon's strands open at `u`, `t`, as a share of the height. */
export declare const spreadAt: (ribbon: Ribbon, u: number, t: number) => number;
/** Strand `i`'s height at `u`, `t`, as a share of the height. */
export declare const strandAt: (ribbon: Ribbon, i: number, u: number, t: number) => number;
/** The turn every strand of the ribbon shares at `u`, `t`, in radians. */
export declare const turnAt: (ribbon: Ribbon, u: number, t: number) => number;
/** How far strand `i` trails the ribbon's turn, in radians. */
export declare const lagOf: (ribbon: Ribbon, i: number) => number;
/** One strand as `steps + 1` [x, y] px points across a w×h window. */
export declare const strandPoints: (ribbon: Ribbon, i: number, t: number, w: number, h: number, steps?: number) => [number, number][];
/** The sparkles' seeds. */
export declare const sparkleSeeds: (spec?: SparkleSpec) => SparkleSeed[];
/** One sparkle at `t` s on a w×h window. */
export declare const sparkleAt: (s: SparkleSeed, t: number, w: number, h: number, spec?: SparkleSpec, ribbon?: Ribbon) => Sparkle;
/** The tile mark for a 64-grid header svg; %1 is its wash, %2 its ink. */
export declare const PLAYSTENCIL_LOGO: { inner: string };
/** The mark's ink on a pale ground. */
export declare const PALE_INK: string;
/** `art` with its wash (%1, the ground `accent` lays the page on) and its ink (%2, grey on a pale ground) filled. */
export declare const playStencilLogoArt: (art: string, accent: string | null | undefined) => string;
/** The favicon in `hex`. */
export declare const playStencilFavicon: (hex: string | null | undefined) => string;
