// Plain text to the clipboard: the async API, else the older copy command. A page with no clipboard API (http
// on a network address: Linux and other devices on the LAN, user report) still copies, from a hidden field of
// its own, so nothing on show is selected.
const copyByCommand = (text, doc) => {
  if (!doc?.execCommand || !doc.body) return false;
  const was = doc.activeElement;
  let area = null;
  try {
    area = Object.assign(doc.createElement('textarea'), { value: text, readOnly: true });
    area.setAttribute('aria-hidden', 'true');
    area.style.cssText = 'position:fixed;left:-9999px;top:0;opacity:0;pointer-events:none';
    doc.body.appendChild(area);
    area.select();
    return !!doc.execCommand('copy');
  } catch { return false; } finally {
    area?.remove();
    was?.focus?.({ preventScroll: true });
  }
};

// False when the page may not write it either way; the caller owns what is said then.
export const copyText = async (text, { doc = globalThis.document, nav = globalThis.navigator } = {}) => {
  try {
    if (nav?.clipboard?.writeText) { await nav.clipboard.writeText(text); return true; }
  } catch { /* refused: the command below */ }
  return copyByCommand(text, doc);
};
