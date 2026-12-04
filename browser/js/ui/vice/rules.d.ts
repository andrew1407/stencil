// The vice skin's table and the pure rules over it (config/vice.json).
import type { WordLine } from '../webcore/rules.js';
export interface ViceConfig {
  sceneVersion: number;
  look: { motion: { mode: string; drawing: string }; accent: string; theme: 'light' | 'dark' };
  image: { width: number; height: number; src: string; sea: string };
  word: { stroke: string; thickness: number; colors: string[]; widthShare: number; centerYShare: number };
  strings: { off: string; project: string; imageName: string };
  logo: { inner: string };
  icons: { rim: [number, string]; stroke: number };
}
export declare const VICE: ViceConfig;
/** The value the skin stamps on `<html data-skin>`. */
export declare const SKIN_NAME: string;
export declare const OFF_TOAST: string;
export declare const PROJECT_NAME: string;
export declare const IMAGE_NAME: string;
/** STENCIL as seven closed, locked, pink-filled lines across the top of a w×h image. */
export declare const wordLines: (w: number, h: number) => WordLine[];
