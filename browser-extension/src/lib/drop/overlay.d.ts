import type { ShellTheme } from '../prefs/shellTheme.js';

/** The kit, content/pageKit/modalStyle.js and modal.js: the files injected ahead of the modal. */
export declare const MODAL_FILES: string[];
/** Mounts the quick-crop modal shell; runs injected after MODAL_FILES and closes over nothing. */
export declare function mountStencilModal(url: string, title: string, readyTimeoutMs: number, theme?: ShellTheme): void;
