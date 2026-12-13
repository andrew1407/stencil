// PORT of browser/js/utils/dom.js opensSoftKeyboard: a screen with no hover and no fine pointer answers a focused
// field with its soft keyboard, so a popup opening there leaves the caret out of its field.
export const SOFT_KEYBOARD_MEDIA = '(hover: none) and (pointer: coarse)';
const KEYBOARD_FIELDS = /^(INPUT|TEXTAREA)$/;
export const opensSoftKeyboard = (el, mm = (typeof matchMedia !== 'undefined' ? matchMedia : null)) => {
  if (!el || !(KEYBOARD_FIELDS.test(el.tagName) || el.isContentEditable)) return false;
  try { return !!mm && !!mm(SOFT_KEYBOARD_MEDIA).matches; } catch { return false; }
};
