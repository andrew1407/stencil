// Where the chat transcript stands while the panel is shut, put back as it opens (scrollMemory.js).

/** Watches `transcript`'s scrolling; the returned function puts its end, or the place scrolled up to, back. */
export declare function wireScrollMemory(transcript: HTMLElement): () => void;
