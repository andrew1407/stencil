export interface FsPanels {
  showControlsPanel(): void;
  hideControlsPanel(): void;
  showPointsPanel(): void;
  hidePointsPanel(): void;
  /** Cancel a pending controls auto-hide (hovering the strip, or a drag); a strip still dissolving comes back. */
  pauseControlsHide(): void;
  /** Cancel a pending points auto-hide (hovering the panel or its resizer); a list still dissolving comes back. */
  pausePointsHide(): void;
  /** Leaving fullscreen: timers cleared, clouds settled, both panels hidden at once. */
  reset(): void;
}

/** The points list's gather clock; the stylesheet's handle fade rides the same number. */
export declare const POINTS_DUST_IN_MS: number;

/** A panel's flight past its own edge: 'poured' while Sliding's picture flies (`landed` runs as it lands;
 * it pours where `pointer`, client px, crossed the edge),
 * true while the motes fly, false once the reveal is handed back to the panel's own CSS slide. */
export declare function panelDust(panel: HTMLElement, dock: 'top' | 'right', hiding: boolean, inMs?: number,
                                  landed?: (() => void) | null, pointer?: { x: number; y: number } | null): boolean | 'poured';

/** The two slide-in panels and their auto-hide timers. `showPoints` re-clones the list; `dust` is panelDust unless a test supplies its own. */
export declare function createFsPanels(deps: {
  fsControlsPanel: HTMLElement;
  fsPointsPanel: HTMLElement;
  showPoints: () => void;
  dust?: typeof panelDust;
}): FsPanels;
