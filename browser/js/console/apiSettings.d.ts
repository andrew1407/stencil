// The console facade's settings: the drawing, compare, page, theme, motion, notice and voice
// preferences, each a read/write key. Part of the facade's types (stencilApi.d.ts), which
// declares the value types named here.
import type { ColorInput, LineStyle, ImageFilter, CompareMode, Unit, DrawMode, MotionMode, NotifyChannel } from './stencilApi.js';

export interface StencilSettings {
  lineColor: ColorInput;
  /** '' = points follow lineColor. */
  pointColor: ColorInput;
  thickness: number;
  pointSize: number;
  lineStyle: LineStyle;
  /** Alias of showPoints. */
  pointStyle: boolean;
  showPoints: boolean;
  showLines: boolean;
  filter: ImageFilter;
  compareMode: CompareMode;
  /** Divider position 0..1 for the split modes. */
  compareSplit: number;
  filterColor: ColorInput;
  unit: Unit;
  /** Case-insensitive ISO name ('a3', 'B5', 'c10') or 'custom'. */
  pageSize: string;
  /** cm; applies when pageSize === 'custom'. */
  pageWidth: number;
  pageHeight: number;
  /** How the pixels map onto the page (case-insensitive); the canvas never stretches. */
  pageFit: 'crop' | 'fitPortrait' | 'fitLandscape' | 'placePortrait' | 'placeLandscape';
  /** Where a place* fit sets the image on its page. */
  pageAnchor: 'center' | 'bottomLeft' | 'bottomRight' | 'topLeft' | 'topRight' | 'bottomCenter' | 'topCenter' | 'leftCenter' | 'rightCenter';
  darkTheme: boolean;
  /** A preset key persists + syncs; a hex is a custom accent for THIS page only. */
  mainTheme: string;
  readonly mainThemes: string[];
  /** Active project's accent colour; '' = neutral. Throws without an active project. */
  projectColor: string;
  description: string;
  /** Read: string[]. Write an array entry per keyword, or one comma/newline separated string. */
  keywords: string[] | string;
  drawMode: DrawMode;
  /** ms, clamped 100–3000. */
  holdDrawDelay: number;
  allowFormulas: boolean;
  formulaX: string;
  formulaY: string;
  /** How a stroke draws: 'particles' (the default), 'neon', 'transition' or 'none'; true / false set the default / 'none'. */
  drawingAnimations: 'particles' | 'neon' | 'transition' | 'none' | boolean;
  readonly drawingStyles: ('particles' | 'neon' | 'transition' | 'none')[];
  motionMode: MotionMode;
  readonly motionModes: MotionMode[];
  /** How fast the interface animates, 0.1–1 (clamped); 0.37, the default, is the tuned pace. */
  motionSpeed: number;
  /** How fast the consoles reveal new output, 0.01–1 (clamped); 1 shows it at once. */
  consoleSpeed: number;
  /** Many windows open at once: no backdrop, and a click outside closes none. Off, one window
   *  at a time dims and blurs the page behind it. */
  multiWindow: boolean;
  /** Every tab of this browser wears one look and follows a change made in any; false, the default, keeps each its own. */
  syncVisuals: boolean;
  /** Where a notice shows: in the app, or the browser's own once its permission is granted. */
  notifyChannel: NotifyChannel;
  fillColor: ColorInput;
  selectionGlow: ColorInput;
  hoverRing: ColorInput;
  focusRing: ColorInput;
  /** 'default' (English) or a BCP-47 tag. */
  voiceInputLanguage: string;
  /** ms, clamped 500–10000. */
  voiceSilenceMs: number;
}
