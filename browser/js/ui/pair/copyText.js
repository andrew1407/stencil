// A pairing code (an invite or an answer) to the clipboard, and one from it into its field. Where the
// page may not write it, the code's own box shows for a copy by hand; nothing selects it for the user.
// Used by the Host tab's invite cards and the Join tab. Desktop twin: PairDialog::pasteInto.

import { copyText } from '../clipboard/text.js';

export const copyCode = async (text, el) => {
  if (await copyText(text)) return true;
  if (el) el.hidden = false;
  return false;
};

// The clipboard's code into `field`, its input event gating the button beside it, less the ASCII white space a
// decoder strips (contract §8: space, tab, CR, LF), so a code wrapped over lines arrives whole. '' once pasted, else why not.
export const pasteText = async (field) => {
  let text = '';
  try { text = (await navigator.clipboard.readText()).replace(/[ \t\r\n]+/g, ''); } catch {
    field?.focus();
    return 'This browser would not read the clipboard — paste into the field instead';
  }
  field?.focus();
  if (!text) return 'The clipboard holds no text — copy the code first';
  field.value = text;
  field.dispatchEvent(new Event('input', { bubbles: true }));
  return '';
};
