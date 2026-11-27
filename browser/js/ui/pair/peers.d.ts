import type { PairController, PairState } from '../../net/pair/controller.js';
/** The status band's one line for a state. */
export declare const statusText: (s: PairState) => string;
/** The key a guest keeps the inviting tab's name under. */
export declare const HOST_TAB: string;
export declare const wirePeers: (ctl: PairController, byId: (id: string) => HTMLElement, tabNames?: Map<string, string>) => { render(s?: PairState, animate?: boolean): void };
/** Toasts for the pairing on every road in: a guest's join, access and end, a host's guests coming, changing and going. Returns its dispose. */
/** What a guest-deleted file is called in a toast: `the video`, `the saved chat`, `variant N`. */
export declare const fileWords: (kind: string) => string;
export declare const wireNotices: (ctl: PairController, tabNames?: Map<string, string>, say?: (text: string, kind?: string) => void) => () => void;
