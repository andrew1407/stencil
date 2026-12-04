// The console prompt's skinned block caret (blockCaret.js).
export declare function caretCell(
  value: string, at: number | null | undefined, widthOf: (text: string) => number, spacing?: number,
): { x: number; w: number; under: string };
export declare function attachBlockCaret(input: HTMLInputElement, caret: HTMLElement, doc?: Document): () => void;
