import type { ModalFlight } from './shell.js';
/** How long the close flight lasts — the dust's own clock (config/motion.json). */
export declare const MODAL_CLOSE_MS: number;
/** The client rect of the element while really on screen; else null. */
export declare const shownRect: (el: unknown) => { left: number; top: number; right: number; bottom: number; width: number; height: number } | null;
/** The grow-from-the-icon / pour-back flight for one overlay and its box. */
export declare function createModalFlight(overlay: unknown, boxOf: () => unknown): ModalFlight;
