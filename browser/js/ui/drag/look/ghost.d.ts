/** Dresses the ghost `el` in the mode's look, in `source`'s face when given; `destroy` stops its shards, `live` counts them. */
export declare function lookGhost(el: HTMLElement, source?: Element | null): { destroy(): void; readonly live?: number };
