/** Alpha 0..1 of a computed CSS colour; 0 for 'transparent' or empty. */
export declare function alphaOf(css: string | null | undefined): number;
/** A computed comma list (background-image, -size …) split into its top-level layers, 'none' dropped. */
export declare function layersOf(css: string | null | undefined): string[];
/** The inline style a ghost of `li` wears: an opaque background built from the list's, its gradients placed as
 *  they fall behind the row, its text and corners. */
export declare function rowLook(
  li: Element, style?: (el: Element) => Partial<CSSStyleDeclaration>,
): Record<string, string>;
/** wireIconDrag's `dressGhost` for a list row. */
export declare function dressRowGhost(ghost: HTMLElement, li: Element): void;
