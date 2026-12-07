import type { StagePoint } from '../../lib/logo/stageRules.js';
export declare const OFF_TOAST: string;
export declare const AQUA_OFF_TOAST: string;
export declare const RETROWAVE_OFF_TOAST: string;
/** The vice skin's off notice (vice.json strings.off). */
export declare const VICE_OFF_TOAST: string;
/** The destiny skin's off notice (destiny.json strings.off). */
export declare const DESTINY_OFF_TOAST: string;
/** The creed skin's off notice (creed.json strings.off). */
export declare const CREED_OFF_TOAST: string;
/** Every show this page can run: the browser's list without the image-painting pink one. */
export declare const PAGE_SHOWS: readonly string[];
export declare const showActive: (name: string) => boolean;
export declare const clearWay: (doc?: Document) => void;
export declare const activateShow: (name: string, origin?: StagePoint | null,
  opts?: { replace?: boolean }) => boolean;
export declare const setShow: (name: string, on: boolean, origin?: StagePoint | null) => void;
export declare const heldShow: () => string | null;
export declare const wireLogoHold: (wrap: Element | null | undefined, opts?: { holdMs?: number }) => void;
