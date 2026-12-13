import type { DrawingApp } from '../../core/drawingApp.js';
import type { StencilElement } from '../base.js';
import type { CoordLatch } from './coordLatch.js';
import type { TipPointer } from './placement.js';

/** The body rows a box `room` px tall holds under its header row (desktop tipTable fitTipRows). */
export declare function tipRowsFit(room: number, rowPx?: number): number;

/** The hover/coordinate tooltip: owns its dynamically-filled DOM and show/hide/position logic. */
export declare class StencilTooltip extends StencilElement {
  app: DrawingApp | null;
  showTimer: ReturnType<typeof setTimeout> | null;
  pendingKey: string | null;
  pendingReveal: (() => void) | null;
  shownKey: string | null;
  /** The markup innerHTML last received; an identical rebuild is skipped. */
  lastMarkup: string | null;
  /** The coordinate table's value cells, keyed by the row labels they were built under. */
  coordCells: { shape: string; cells: HTMLElement[] } | null;
  /** Ctrl/⌘ tapped twice: the coordinate readout shows as if the key were held. */
  coordLatch: CoordLatch;
  /** A line table's body row as last measured, px. */
  rowPx: number;
  /** What it was last shown for: a finger (applyTouch) places it above the touch, a cursor beside it. */
  pointer: TipPointer;
  static readonly SHOW_DELAY_MS: number;
  static readonly IN_MS: number;
  static readonly OUT_MS: number;

  static inner(): string;
  static template(): string;
  wire(app: DrawingApp): void;
  applyHover(clientX: number, clientY: number, x: number, y: number, mods: { altKey?: boolean; ctrlKey?: boolean; metaKey?: boolean; shiftKey?: boolean }, immediate?: boolean, lineAt?: number, pointAt?: null): void;
  /** What hovering (x, y) would show, at once and unmodified, placed above a finger lifted at the client point. */
  applyTouch(clientX: number, clientY: number, x: number, y: number): void;
  /** `immediate` false: a fresh target waits the tip delay (a Ctrl/⌘ press, so a double tap never flashes it). */
  refresh(mods: { altKey?: boolean; ctrlKey?: boolean; metaKey?: boolean; shiftKey?: boolean }, immediate?: boolean): void;
  scheduleShow(key: string, revealFn: () => void, immediate: boolean): void;
  show(clientX: number, clientY: number, x: number, y: number): void;
  showLine(clientX: number, clientY: number, line: { points: { x: number; y: number }[] }, showAll: boolean): void;
  dust(clientX: number, clientY: number, enter: boolean): void;
  /** Builds the coordinate table once per set of row labels, then rewrites only its numbers. */
  showCoordRows(rows: [label: string, x: number | string, y: number | string][]): void;
  /** innerHTML = html, unless it is what the tooltip already shows. */
  setMarkup(html: string): void;
  reveal(clientX: number, clientY: number): void;
  position(clientX: number, clientY: number): void;
  hide(): void;
}
