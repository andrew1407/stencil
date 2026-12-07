// The context menu's entry grow against its flyouts.
/** The CSS animations running on `item`'s panel and every panel above it. */
export declare const panelGrowsOf: (item: Element, menu: Element) => Animation[];
/** Runs `open` once `grows` settle, unless another wait or `cancel` came after it. */
export declare const createGrowWait: () => { after: (grows: Animation[], open: () => void) => void; cancel: () => void };
