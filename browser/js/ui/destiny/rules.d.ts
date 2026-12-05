// The destiny skin's table and the pure rules over it (config/destiny.json).
import type { WordLine } from '../webcore/rules.js';
type Stops = [string, number][];
/** An ember: a glowing ellipse at (x, y), `len` along its heading `rot` (radians) and `wid` across. */
export interface Ember { x: number; y: number; len: number; wid: number; rot: number; alpha: number; color: string }
export interface DestinyConfig {
  sceneVersion: number;
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  image: {
    width: number; height: number; background: string;
    halo: { rShare: number; alpha: number; colors: Stops };
    burst: { cxShare: number; cyShare: number; rShare: number; innerShare: number; count: number; seed: number; swirl: number;
      jitter: number; length: [number, number]; width: [number, number]; alpha: [number, number]; glow: number;
      glowAlpha: number; colors: Stops };
    sigil: { rShare: number; bandShare: number; dropShare: number; rim: string; rimWidth: number; fill: [string, number][];
      glow: string; glowShare: number;
      swirl: { count: number; seed: number; length: [number, number]; width: [number, number]; alpha: [number, number];
        colors: Stops } };
  };
  word: { stroke: string; thickness: number; colors: string[]; widthShare: number; centerYShare: number };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string };
  icons: { rim: number; ink: string; cut: number; sheen: [number, string][] };
}
export declare const DESTINY: DestinyConfig;
/** The value the skin stamps on `<html data-skin>`. */
export declare const SKIN_NAME: string;
export declare const OFF_TOAST: string;
export declare const PROJECT_NAME: string;
export declare const IMAGE_NAME: string;
/** A stable 0–1 noise for index `i` under `salt`. */
export declare const noise: (i: number, salt: number) => number;
/** `stops` read at t (0–1) as '#rrggbb'. */
export declare const colorAt: (stops: Stops, t: number) => string;
/** The burst's embers round the picture's centre. */
export declare const burstEmbers: (w: number, h: number) => Ember[];
/** The fire triangle: its centre, radius, and outer and inner corners. */
export declare const sigilTriangle: (w: number, h: number) => { cx: number; cy: number; R: number; outer: [number, number][]; inner: [number, number][] };
/** The embers spiralling inside the triangle. */
export declare const swirlEmbers: (w: number, h: number) => Ember[];
/** STENCIL as seven closed, locked, red-filled lines across the top of a w×h image. */
export declare const wordLines: (w: number, h: number) => WordLine[];
