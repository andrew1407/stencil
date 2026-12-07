// The playstencil page's moving sky layer.
/** The class of the one sky layer under `<body>`. */
export declare const SKY_CLASS: string;
/** Put the sky layer first in `doc.body` (on, replacing any there) or take it out (off). */
export declare const setPlayStencilSky: (doc: Document | null | undefined, on: boolean) => void;
/** Restarts the sky's wave in the page's current colour. */
export declare const retintPlayStencilSky: (doc: Document | null | undefined) => void;
