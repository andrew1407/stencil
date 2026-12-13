// PORT of browser/js/utils/dom.js opensSoftKeyboard: a popup opening on a touch screen leaves its field unfocused.
export declare const SOFT_KEYBOARD_MEDIA: string;
/** Whether focusing `el` would raise a soft keyboard: a text field on a screen with no hover and a coarse pointer. */
export declare const opensSoftKeyboard: (el: Element | null | undefined, mm?: ((q: string) => MediaQueryList) | null) => boolean;
