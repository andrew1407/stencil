// The page's lamp frames: what startLamps (lamps.js) favours and where it keeps to while a window blocks.
/** The big tubes, which take FRAME_SHARE of the picks while any is on screen. */
export declare const FRAME_SELECTOR: string;
/** The open windows a flicker keeps to while they block the page. */
export declare const OPEN_WINDOW_SELECTOR: string;
/** The open windows blocking `doc` now; empty while none does. */
export declare const blockingWindows: (doc: Document) => Element[];
/** startLamps' page options: the frames and the blocking windows. */
export declare const LAMP_PAGE: Readonly<{ frames: string; blocking: (doc: Document) => Element[] }>;
