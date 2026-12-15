// This machine's name, which a hosting console or a paired peer prints, and the one the docs show instead:
// its host name's first label, as cli/src/console/handlers/pair/state.zig deviceName takes it.
import os from 'node:os';

export const DEVICE = os.hostname().split('.')[0];
export const SHOWN_DEVICE = 'Studio';

/** `text` with this machine's name put as the docs show it. */
export const maskDevice = (text) => (DEVICE.length > 2 ? text.split(DEVICE).join(SHOWN_DEVICE) : text);

/** In a page (an init script): every text node and field value that names this machine, as it lands. */
export const maskInPage = ([device, shown]) => {
  const fix = (node) => {
    if (node.nodeType === Node.TEXT_NODE && node.data.includes(device)) node.data = node.data.split(device).join(shown);
    if (node.nodeType === Node.ELEMENT_NODE) for (const k of node.childNodes) fix(k);
  };
  new MutationObserver((records) => {
    for (const r of records) {
      if (r.type === 'characterData') fix(r.target);
      for (const n of r.addedNodes ?? []) fix(n);
    }
  }).observe(document, { subtree: true, childList: true, characterData: true });
};
