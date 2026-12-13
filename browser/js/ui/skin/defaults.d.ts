// The defaults a reset returns to: the skin's look while one is on, else the app's own.
/** The interface animation a reset picks: 'none' under webcore, 'slide' under aqua, else the app's default. */
export declare const defaultMotionMode: (doc?: Document) => string;
/** Whether a reset turns line drawing on: off under webcore, else the app's default. */
export declare const defaultDrawing: (doc?: Document) => boolean;
/** The accent preset a reset picks: 'grey' under webcore, 'blue' under aqua, else the app's default. */
export declare const defaultAccent: (doc?: Document) => string;
/** The Appearance mode a reset picks: the face a skin wears ('light' under webcore), else 'system'. */
export declare const defaultThemeMode: (doc?: Document) => string;
