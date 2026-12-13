// Shape of markdownFence.js — the Markdown preview's highlighter for ```stencil fences.
export declare const FENCE_LANGUAGES: readonly string[];
export declare const isStencilFence: (info: string | undefined) => boolean;
export declare const highlightScript: (code: string) => string;
export declare const extendMarkdownIt: <T extends { renderer: { rules: Record<string, unknown> } }>(md: T) => T;
