/** Under this many px of canvas the layout overflows rather than shrinks. */
export declare const MIN_CANVAS_WIDTH: number;

/** The panel width `w` clamped to 240–640 px, `maxFactor` of the window and the canvas minimum. */
export declare const clampPanelWidth: (w: number, winW: number, maxFactor?: number) => number;

export interface PanelResizerOptions {
  maxFactor?: number;
  onStart?: () => void;
  onEnd?: () => void;
  /** Re-clamp the dragged width against the live window on every resize. */
  track?: boolean;
}

/** Drags `--coord-panel-width` from the handle; `dispose` removes every listener it added. */
export declare const wirePanelResizer: (resizer: HTMLElement, panel: HTMLElement, opts?: PanelResizerOptions) => {
  isDragging(): boolean;
  dispose(): void;
};
