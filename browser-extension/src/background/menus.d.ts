// Shapes for background/menus.js — the context menu, built on install and startup and on a
// worker start only when storage.session says it is gone.

/** Clear and recreate every item; resolves once they exist. */
export declare const buildMenus: () => Promise<void>;
/** Build only if this browser session has no menu yet; otherwise re-sync the desktop items. */
export declare const ensureMenus: () => Promise<void>;
/** True while a build or check may still clear the menu. */
export declare const menusPending: boolean;
/** Settles when the last build or check has. */
export declare const menusReady: Promise<void>;
/** Whether a desktop URL scheme is configured; cached for the synchronous CTX handler. */
export declare const desktopSchemeSet: boolean;
/** Re-reads the setting and shows/hides the desktop-app menu items to match. */
export declare const syncDesktopMenuVisibility: () => Promise<void>;
