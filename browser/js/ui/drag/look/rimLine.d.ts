import type { DragLook } from './mode.js';

export interface RimRect { left: number; top: number; width: number; height: number }
/** The rim's tuning: CSS px widths/blurs, 0–1 alphas, the neon pulse's period in ms; [rest, hovered] pairs. */
export declare const RIM_LINE: Readonly<{
  padPx: number; edgePx: number;
  outline: { width: number[]; alpha: number[]; coreAlpha: number[] };
  motes: { width: number[]; alpha: number[]; blurPx: number[] };
  neon: { width: number[]; alpha: number[]; blurPx: number[]; periodMs: number[]; coreAlpha: number[] };
}>;
/** The glow's strokes under a rim: [share of blurPx added each side, share of the rim's alpha]. */
export declare const GLOW_PASSES: ReadonlyArray<readonly [number, number]>;
/** The target grown by `pad`, held inside a vw×vh window. */
export declare function rimBox(rect: RimRect, pad?: number, vw?: number, vh?: number): RimRect;
export interface RimStyle { colour: string; radius: number }
/** The target's ring colour (--drop-ring) and corner radius. */
export declare function rimStyleOf(el: Element): RimStyle;
export declare function paintRimLine(ctx: CanvasRenderingContext2D, rect: RimRect,
  target: { look: DragLook; over: boolean; style: RimStyle }, tMs: number): void;
