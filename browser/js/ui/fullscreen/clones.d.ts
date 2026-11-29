/** Renames each svg's own ids under `prefix` (default 'fs-') and repoints its url(#…) and #… references. */
export declare const ownSvgIds: (root: ParentNode, prefix?: string) => void;
/** Rebuild the fullscreen controls strip from the live `#controls-body .controls`. */
export declare function populateFsControls(fsControlsPanel: HTMLElement): void;
/** Drops the controls copy and its mirror listeners, so the live controls own their ids again. */
export declare const clearFsControls: (fsControlsPanel: HTMLElement | null) => void;

/** Relay every interaction on a cloned control to its original, and mirror back; returns the unbind of the mirror listeners. */
export declare function bindClonedControls(cloneRoot: HTMLElement, srcRoot: HTMLElement): () => void;

/** Releases a points copy kept while one of its fields was typed in, refreshing nothing. */
export declare const dropTypingHolds: () => void;
/** Rebuild the fullscreen points list from the live `#coord-panel`, with re-prefixed ids. */
export declare function populateFsPoints(fsPointsPanel: HTMLElement, wire?: ((copy: HTMLElement) => void) | null): void;

/** Re-runs `refresh` at most once a frame while `isOn()`, after any row change under `body` (both coordinate-panel tabs). */
export declare const followCoordBody: (body: Element | null, isOn: () => boolean, refresh: () => void) => void;

/** The strip's whole copy: controls, icon drags and the fullscreen menu's twin. */
export declare const copyFsControls: (app: unknown, fsControlsPanel: HTMLElement, fsMenu?: { wireCopyIn(root: Element): void } | null) => void;
/** Re-copies the strip after a Top menu look is saved while `isOn()`; returns the unsubscribe. */
export declare const recopyOnToolbarLayout: (isOn: () => boolean, copy: () => void) => () => void;
