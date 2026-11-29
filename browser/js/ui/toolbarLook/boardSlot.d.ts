/** Where among `els` a drop at (x, y) lands: before the first on a lower row or right of the pointer on its row. */
export declare const insertionIndex: (els: Element[], x: number, y: number) => number;
/** Runs `mutate`, then slides every child of `containers` from where it stood to where it stands now. */
export declare const slide: (containers: Element[], mutate: () => void) => void;
/** A dashed box `source`'s size, holding the place a drop would take. */
export declare const makePlaceholder: (source: Element, kind: 'item' | 'section') => HTMLElement;
/** How many siblings matching `selector` stand before `placeholder`, `source` aside. */
export declare const placeIndex: (placeholder: Element, selector: string, source: Element) => number;
