// The retrowave skin's table and the pure rules over it (config/retrowave.json).
import type { WordLine } from '../webcore/rules.js';
type Stops = [string, number][];
type Ridges = { fill: string; edge: string; wire: string; ridges: [number, number][][] };
export interface RetrowaveConfig {
  sceneVersion: number;
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  image: {
    width: number; height: number; horizonShare: number; sky: Stops; floor: Stops; horizon: string;
    stars: { count: number; seed: number; color: string; maxShare: number; sparkles: number };
    sun: { cxShare: number; cyShare: number; rShare: number; stops: Stops; glow: string; glowShare: number;
      bands: number; bandFromShare: number; bandMinShare: number; bandMaxShare: number };
    mountains: Ridges; hills: Ridges;
    palm: { color: string; fronds: number; frondShare: number };
    palms: { xShare: number; yShare: number; hShare: number; lean: number }[];
    triangles: { color: string; glow: string; shapes: [number, number][][] };
    grid: { color: string; center: string; centerRays: number; glow: string; rows: number; cols: number; lineWidth: number; glowWidth: number };
  };
  word: { stroke: string; thickness: number; colors: string[]; widthShare: number; centerYShare: number };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string; svg: string };
  icons: { halo: [number, number]; tube: number; core: [number, number] };
}
export declare const RETROWAVE: RetrowaveConfig;
/** The value the skin stamps on `<html data-skin>`. */
export declare const SKIN_NAME: string;
export declare const OFF_TOAST: string;
export declare const PROJECT_NAME: string;
export declare const IMAGE_NAME: string;

export interface Point { x: number; y: number; }
/** The horizon's y in an image `h` px tall. */
export declare const horizonY: (h: number) => number;
/** The seeded stars above the horizon: centre, radius and alpha (0–1). */
export declare const starPoints: (w: number, h: number) => { x: number; y: number; r: number; alpha: number }[];
export declare const sunDisc: (w: number, h: number) => { cx: number; cy: number; r: number };
/** The slits across the sun's foot, top to bottom, each thicker than the last. */
export declare const sunBands: (w: number, h: number) => { y: number; h: number }[];
/** A stable 0–1 noise per index and salt. */
export declare const noise: (i: number, salt: number) => number;
/** A ridge's outline down to its base, its peaks, its wireframe struts and the base's y. */
export declare const ridgeWire: (ridge: [number, number][], w: number, h: number) => {
  outline: Point[]; peaks: Point[]; wires: [Point, Point][]; base: number;
};
/** A small palm's trunk and fronds as polylines, and its crown. */
export declare const palmShape: (palm: { xShare: number; yShare: number; hShare: number; lean: number }, w: number, h: number) => {
  trunk: Point[]; leaves: Point[][]; crown: Point;
};
/** The floor grid: row ys easing toward the horizon, and rays out of the vanishing point (`center` = drawn in the centre colour). */
export declare const floorGrid: (w: number, h: number) => {
  ys: number[]; rays: { x0: number; y0: number; x1: number; y1: number; center: boolean }[];
};
/** The neon triangle outlines at the picture's edges. */
export declare const edgeTriangles: (w: number, h: number) => Point[][];
/** STENCIL as seven closed, locked, neon-filled lines across the top of a w×h image. */
export declare const wordLines: (w: number, h: number) => WordLine[];
