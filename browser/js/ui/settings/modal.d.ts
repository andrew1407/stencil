import type { DrawingApp } from '../../core/drawingApp.js';
import type { StencilElement } from '../base.js';

/** True while every shortcut is its default, so Reset All would change nothing. */
export declare const hotkeysAtDefaults: (keys?: { get(id: string): string | null; getDefault(id: string): string | null }) => boolean;

/** The hotkey editor: search, double-click-to-capture, per-row and global reset. */
export declare class StencilSettingsModal extends StencilElement {
  static inner(): string;
  static template(): string;
  wire(app: DrawingApp): void;
}
