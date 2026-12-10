/** Wires the header logo's accent-cycle click, its Alt-hover/right-click menu, and the custom-color picker. */
export declare function wireLogoAccent(logo: HTMLElement | null | undefined): void;
/** A colour option row for `a`, its swatch in `ink`: resting on it previews through `preview`, a click picks. */
export declare function accentOption(a: { key: string; hex: string; label: string }, ink: string,
  preview: { pick(key: string): void; onRowEnter(row: HTMLElement, key: string): void; clearHover(): void }): HTMLLIElement;
