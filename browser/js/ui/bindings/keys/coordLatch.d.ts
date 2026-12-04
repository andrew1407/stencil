// Feeds the tooltip's coordinate latch. Desktop twin: app/meta/HoverTipLatch.cpp.
import type { DrawingApp } from '../../../core/drawingApp.js';
import type { CoordLatch } from '../../tip/coordLatch.js';

/** A Ctrl/⌘ keydown while nothing is pinned: the readout waits the tip delay, so a double tap never flashes it. */
export declare const pressWaits: (e: { type: string; key: string }, latch: CoordLatch) => boolean;

export declare function wireCoordLatch(app: DrawingApp, doc?: Document, win?: Window): void;
