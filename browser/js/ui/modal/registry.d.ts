/** The live handle ui/modal/shell.js registers for one wired window. */
export interface ModalShellApi {
  /**
   * `from` is the control (or a client rect) the opening flies out of, `backTo` where the close
   * returns; `at` puts the window's top-left corner on a client point, inside the viewport, and a
   * window already up at full size only moves there.
   */
  open(from?: unknown, backTo?: unknown, opts?: { stacked?: boolean; at?: { x: number; y: number } | null }): void;
  /** `backTo` overrides where this close lands; anything that is not an anchor is ignored. */
  close(backTo?: unknown): void;
  openPopover(anchorEl: unknown): void;
  toggle(from?: unknown): void;
  isOpen(): boolean;
  /** The id of the overlay the shell is wired over (null when it has none). */
  readonly overlayId: string | null;
  readonly stacked: boolean;
  /** Opens beside whatever is up (the console). */
  readonly aside?: boolean;
  takesEscape(): boolean;
  /** True while it is open in the compact popover shape. */
  isPopover(): boolean;
  /** Raise order among side-by-side windows (0 = never raised). */
  raisedAt: number;
  /** Sets the overlay's stacking level; null hands it back to the stylesheet. */
  setZ(z: number | null): void;
  /** Whether `el` sits inside this window. */
  contains(el: unknown): boolean;
  /** Its dim and blur wait out the windows closing beside it, then fade in. */
  holdBackdrop?(): void;
}

/** The shell wired over `overlayId`, else null. */
export declare function shellFor(overlayId: string | null | undefined): ModalShellApi | null;

/** A region offers the control in its own subtree that opens the window over `overlayId`. */
export declare const offerOpener: (overlayId: string, btn: HTMLElement | null | undefined) => void;
/** The opener offered for `overlayId`, else null. */
export declare const openerOf: (overlayId: string) => HTMLElement | null;

/** Every wired shell, in wire order. */
export declare const modalShells: Set<ModalShellApi>;

/** True when an open window answered this Escape keydown (so fullscreen keeps it). */
export declare function windowTookEscape(e: unknown): boolean;

/** Installs the single document-level Escape listener; safe to call per shell. */
export declare function wireEscapeOnce(): void;

/** Close every open window except `except`; returns the first one closed, else null. */
export declare function closeOpenModal(except?: ModalShellApi | null): ModalShellApi | null;

/** Close every open popover-shaped window except `except`. */
export declare function closeOpenPopovers(except?: ModalShellApi | null): void;

/** Bring a side-by-side window to the top and restack the open ones in raise order. */
export declare function raiseWindow(shell: ModalShellApi): void;

/** Multiple windows switched off: keep the focused window (else the topmost) and close the rest. */
export declare function collapseToOneWindow(doc?: Document): void;

/** Installs the one listener that collapses the windows when multiWindow turns off. */
export declare function wireCollapseOnce(): void;
/** True while any window is up over the editor (its canvas and toolbar then lie under it). */
export declare const anyWindowOpen: () => boolean;
/** True while a window stands as a toolbar icon's popover. */
export declare const anyPopoverOpen: () => boolean;
/** True when the editor's keys must stand down: `target` is inside an open window, a full window is up
 * (single-window mode; not a popover nor the aside console), or the confirm ask is open. */
export declare const editorCovered: (target?: unknown, doc?: Document) => boolean;
