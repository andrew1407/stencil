export declare const syncMenuScrollbar: (menu: HTMLElement | null) => { len: number; pos: number } | null;
/** Scrolls an out-of-view `aria-selected` row to the middle of the list. */
export declare const revealChosen: (menu: HTMLElement | null) => void;
export declare const attachMenuScrollbar: (menu: HTMLElement | null) => () => void;
