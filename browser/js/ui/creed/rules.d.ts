// The creed skin's table and the pure rules over it (config/creed.json).
import type { WordLine } from '../webcore/rules.js';
type Stops = [string, number][];
type Range = [number, number];
/** A mote sheet: seeded discs in a seamless `tile` px square. */
export interface MoteSheet { tile: number; count: number; seed: number; r: Range; alpha: Range; blur: number }
/** A soft disc at (x, y), `r` px, at `alpha`. */
export interface Disc { x: number; y: number; r: number; alpha: number }
/** A sea mote: a disc in `color`, `t` its depth (0 near – 1 far). */
export interface SeaMote extends Disc { color: string; t: number }
/** The page's simulated sea (js/ui/creed/field.js). */
export interface Field {
  count: number; seed: number; spread: number; depth: Range; eye: number; horizonShare: number; focalShare: number;
  speed: number; drift: number; slab: number; size: Range; alpha: Range; fadeFar: number; fadeNear: number;
  waves: { amp: number; kx: number; kz: number; hz: number }[];
  swell: { px: number; length: number; hz: number }; bob: { px: number; hz: number };
  softPx: number; softAlpha: number; colors: Stops; dprMax: number; sprites: number;
}
export interface CreedConfig {
  sceneVersion: number;
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  motes: { color: string; drift: MoteSheet };
  field: Field;
  image: {
    width: number; height: number; sky: Stops; horizonShare: number;
    haze: { count: number; seed: number; rShare: Range; alpha: Range; yShare: Range; color: string };
    sea: { count: number; seed: number; depth: Range; spread: number; size: Range; alpha: Range; glow: number;
      glowAlpha: number; colors: Stops };
    glow: { color: string; heightShare: number; alpha: number; lineAlpha: number };
    bokeh: { count: number; seed: number; r: Range; alpha: Range; yShare: Range; color: string };
  };
  word: { stroke: string; thickness: number; colors: string[]; widthShare: number; centerYShare: number };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string; crest: string[] };
}
export declare const CREED: CreedConfig;
/** The value the skin stamps on `<html data-skin>`. */
export declare const SKIN_NAME: string;
export declare const OFF_TOAST: string;
export declare const PROJECT_NAME: string;
export declare const IMAGE_NAME: string;
/** A stable 0–1 noise for index `i` under `salt`. */
export declare const noise: (i: number, salt: number) => number;
/** A sheet's discs, each near an edge repeated across it. */
export declare const sheetDiscs: (spec: MoteSheet) => Disc[];
/** A sheet as an SVG document in `color`. */
export declare const sheetSvg: (spec: MoteSheet, color?: string) => string;
/** A sine round `mid`, two `tile` wavelengths long from `phase`, as [x, y] points. */
export declare const wavePoints: (tile: number, mid: number, amplitude: number, phase?: number, steps?: number) => [number, number][];
/** An SVG document as a CSS `url("data:…")`. */
export declare const svgUrl: (svg: string) => string;
/** A sheet as a CSS `url("data:…")`. */
export declare const sheetUrl: (spec: MoteSheet, color?: string) => string;
/** The picture's sea of motes in perspective, far ones first. */
export declare const seaMotes: (w: number, h: number) => SeaMote[];
/** The picture's haze blobs. */
export declare const hazeBlobs: (w: number, h: number) => Disc[];
/** The picture's out-of-focus bokeh discs. */
export declare const bokehDiscs: (w: number, h: number) => Disc[];
/** STENCIL as seven closed, locked, gold-filled lines across the top of a w×h image. */
export declare const wordLines: (w: number, h: number) => WordLine[];
