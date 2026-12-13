/** One edge panel's reveal: `pause` re-shows a panel still dissolving, `keep` only calls off a pending hide,
 * `adopt` marks a panel already on screen as shown, `settle` puts it away at once, `forget` drops its shown
 * state without settling a flight; `setFlight` names the group it flies with as one block. */
export interface FsPanel {
  show(e?: Event): void;
  hide(e?: Event): void;
  pause(e?: Event): void;
  keep(): void;
  adopt(): void;
  settle(): void;
  forget(): void;
  isShown(): boolean;
  el: HTMLElement;
  ms: number | undefined;
  setFlight(fn: () => { outer: Box | null; inMs: number | undefined } | null): void;
}

interface Box { left: number; top: number; width: number; height: number }
/** The box panels revealed together hold, so each flies from the group's outer edge; null when none measures. */
export declare const unionBox: (panels: HTMLElement[], dock: 'top' | 'right' | 'left' | 'bottom') => Box | null;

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
  controls: FsPanel;
  points: FsPanel;
}

/** One panel's reveal, auto-hide and flight; `dock` may be a function (a chat's edge moves), and a hide waits while `holds()`. */
export declare const makeFsPanel: (deps: {
  panel: HTMLElement;
  dock: 'top' | 'right' | 'left' | 'bottom' | (() => 'top' | 'right' | 'left' | 'bottom');
  inMs?: number;
  dust: typeof panelDust;
  before?: (revealing: boolean) => void;
  after?: () => void;
  holds?: () => boolean;
}) => FsPanel;

/** The class a panel wears for its whole exit, poured or dusted. */
export declare const LEAVING_CLASS: string;

/** The points list's gather clock; the stylesheet's handle fade rides the same number. */
export declare const POINTS_DUST_IN_MS: number;

/** A panel's flight past its own edge (or `outer`'s, a group's): 'poured' while Sliding's picture flies (`landed` runs as it lands;
 * it pours where `pointer`, client px, crossed the edge),
 * true while the motes fly, false once the reveal is handed back to the panel's own CSS slide. */
/** The point a panel's motes leave for and come from: past `dock`'s edge, or its middle when a pinned chat is docked there. */
export declare const awayFrom: (box: Box | null, dock: 'top' | 'right' | 'left' | 'bottom', chat?: Element | null) => { x: number; y: number } | null;
export declare function panelDust(panel: HTMLElement, dock: 'top' | 'right' | 'left' | 'bottom', hiding: boolean, inMs?: number,
                                  landed?: (() => void) | null, pointer?: { x: number; y: number } | null,
                                  outer?: Box | null): boolean | 'poured';

/** The two slide-in panels and their auto-hide timers; `dust` is panelDust unless a test supplies its own. */
export declare function createFsPanels(deps: {
  fsControlsPanel: HTMLElement;
  fsPointsPanel: HTMLElement;
  dust?: typeof panelDust;
}): FsPanels;
