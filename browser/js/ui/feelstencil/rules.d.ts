// The feelstencil skin's table and the pure rules over it (config/feelstencil.json).
import type { WordLine } from '../webcore/rules.js';
export interface FeelTile { rect: [number, number, number, number]; label: string; dark?: boolean; focus?: boolean }
/** A picture tile placed in px. */
export interface PlacedTile { x: number; y: number; w: number; h: number; label: string; dark: boolean; focus: boolean }
export interface FeelStencilConfig {
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  sceneVersion: number;
  image: { width: number; height: number; ground: [string, number][]; tile: [string, string]; dark: string;
    pivots: string[]; pivotYShare: number; tiles: FeelTile[];
    orb: { xShare: number; yShare: number; rShare: number }; caption: { text: string; yShare: number } };
  word: { lines: { text: string; centerYShare: number }[]; cellShare: number; glyphs: Record<string, [number, number][]>;
    stroke: string; thickness: number; colors: string[] };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string };
}
export declare const FEELSTENCIL: FeelStencilConfig;
/** The value the skin stamps on `<html data-skin>`. */
export declare const SKIN_NAME: string;
export declare const OFF_TOAST: string;
export declare const PROJECT_NAME: string;
export declare const IMAGE_NAME: string;
/** Grass: the tile colour when the pick is junk. */
export declare const DEFAULT_TILE: string;
/** The colour every tile is laid in: the accent hex lower-cased, null for junk. */
export declare const tileHex: (hex: string | null | undefined) => string | null;
export declare const MIN_WHITE_CONTRAST: number;
export declare const tileInk: (hex: string | null | undefined) => string;
/** The picture's tiles placed on a w×h image. */
export declare const tileRects: (w: number, h: number, tiles?: FeelTile[]) => PlacedTile[];
/** STENCIL over LIVE as closed, locked, filled lines inside the panel of a w×h image. */
export declare const wordLines: (w: number, h: number) => WordLine[];
