// A subset of the canonical common/config/icons.json plus extension-only glyphs;
// tests/dataParity.test.js pins every shared entry byte-for-byte. Injected surfaces
// (lib/drop/overlay.js) inline their own SVG to stay import-free.
export const ICONS = Object.freeze({
  'chevron-down':  '<polyline points="6 9 12 15 18 9"/>',
  'chevron-up':    '<polyline points="18 15 12 9 6 15"/>',
  'chevron-right': '<polyline points="9 18 15 12 9 6"/>',
  'pencil':    '<path d="M12 20h9"/><path d="M16.5 3.5a2.121 2.121 0 0 1 3 3L7 19l-4 1 1-4 12.5-12.5z"/>',
  'check':     '<polyline class="ic-tick" points="4 12 9 17 20 6"/>',
  'x':         '<line class="ic-stroke" x1="18" y1="6" x2="6" y2="18"/><line class="ic-stroke" x1="6" y1="6" x2="18" y2="18"/>',
  'crop':      '<path class="ic-crop-bl" d="M6.13 1L6 16a2 2 0 0 0 2 2h15"/><path class="ic-crop-tr" d="M1 6.13L16 6a2 2 0 0 1 2 2v15"/>',
  'rotate-ccw':'<polyline points="1 4 1 10 7 10"/><path d="M3.51 15a9 9 0 1 0 2.13-9.36L1 10"/>',
  'rotate-cw': '<polyline points="23 4 23 10 17 10"/><path d="M20.49 15a9 9 0 1 1-2.12-9.36L23 10"/>',
  'save':      '<path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"/><polyline points="17 21 17 13 7 13 7 21"/><polyline points="7 3 7 8 15 8"/>',
  'duplicate': '<rect x="9" y="9" width="13" height="13" rx="2"/><line class="ic-plus" x1="15.5" y1="12.5" x2="15.5" y2="18.5"/><line class="ic-plus" x1="12.5" y1="15.5" x2="18.5" y2="15.5"/><path class="ic-back" d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/>',
  'download':  '<path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><g class="ic-arrow"><polyline points="7 10 12 15 17 10"/><line x1="12" y1="15" x2="12" y2="3"/></g>',
  'gear':      '<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>',
  'refresh':   '<polyline points="23 4 23 10 17 10"/><polyline points="1 20 1 14 7 14"/><path d="M3.51 9a9 9 0 0 1 14.85-3.36L23 10M1 14l4.64 4.36A9 9 0 0 0 20.49 15"/>',
  'calendar':  '<rect x="3" y="4" width="18" height="18" rx="2" ry="2"/><g class="ic-rings"><line x1="16" y1="2" x2="16" y2="6"/><line x1="8" y1="2" x2="8" y2="6"/></g><line x1="3" y1="10" x2="21" y2="10"/>',
  'external':  '<path d="M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6"/><g class="ic-arrow"><polyline points="15 3 21 3 21 9"/><line x1="10" y1="14" x2="21" y2="3"/></g>',
  'link':      '<path class="ic-link-a" d="M10 13a5 5 0 0 0 7.54.54l3-3a5 5 0 0 0-7.07-7.07l-1.72 1.71"/><path class="ic-link-b" d="M14 11a5 5 0 0 0-7.54-.54l-3 3a5 5 0 0 0 7.07 7.07l1.71-1.71"/>',
  'share':     '<circle class="ic-node" cx="18" cy="5" r="3"/><circle class="ic-node" cx="6" cy="12" r="3"/><circle class="ic-node" cx="18" cy="19" r="3"/><line x1="8.59" y1="13.51" x2="15.42" y2="17.49"/><line x1="15.41" y1="6.51" x2="8.59" y2="10.49"/>',
  'incognito': '<g class="ic-brim"><path d="M2 12h20"/><path d="M5 12l1.6-5.3A2 2 0 0 1 8.5 5.3h7a2 2 0 0 1 1.9 1.4L19 12"/></g><g class="ic-glasses"><circle cx="6.5" cy="15.5" r="2.8"/><circle cx="17.5" cy="15.5" r="2.8"/><path d="M9.3 15a2.8 2.8 0 0 1 5.4 0"/></g>',
  'monitor':   '<rect class="ic-screen" x="2" y="3" width="20" height="14" rx="2"/><line x1="8" y1="21" x2="16" y2="21"/><line x1="12" y1="17" x2="12" y2="21"/>',
  'server':    '<rect x="2" y="2" width="20" height="8" rx="2"/><rect x="2" y="14" width="20" height="8" rx="2"/><line class="ic-led" x1="6" y1="6" x2="6.01" y2="6"/><line class="ic-led" x1="6" y1="18" x2="6.01" y2="18"/>',
  'sidebar':   '<rect x="3" y="3" width="18" height="18" rx="2"/><line x1="15" y1="3" x2="15" y2="21"/>',
  'flag':      '<path class="ic-cloth" d="M4 15s1-1 4-1 5 2 8 2 4-1 4-1V3s-1 1-4 1-5-2-8-2-4 1-4 1z"/><line x1="4" y1="22" x2="4" y2="15"/>',
  'pin':       '<path d="M12 17v5"/><path d="M9 10.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24V16a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V7a1 1 0 0 1 1-1 2 2 0 0 0 0-4H8a2 2 0 0 0 0 4 1 1 0 0 1 1 1z"/>',
  'moon':      '<path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/>',
  'image':     '<rect x="3" y="3" width="18" height="18" rx="2"/><circle class="ic-orb" cx="8.5" cy="8.5" r="1.5"/><polyline class="ic-ridge" points="21 15 16 10 5 21"/>',
  'dots':      '<circle class="ic-dot" cx="5" cy="12" r="1.6"/><circle class="ic-dot" cx="12" cy="12" r="1.6"/><circle class="ic-dot" cx="19" cy="12" r="1.6"/>',
  'trash':     '<g class="ic-lid"><polyline points="3 6 5 6 21 6"/><path d="M10 6V4a2 2 0 0 1 2-2h0a2 2 0 0 1 2 2v2"/></g><path d="M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6"/><line x1="10" y1="11" x2="10" y2="17"/><line x1="14" y1="11" x2="14" y2="17"/>',
  'sparkle':   '<g transform="translate(0 1.5)"><path d="M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z"/><circle class="ic-dot" cx="8.5" cy="10" r="1.1" fill="currentColor" stroke="none"/><circle class="ic-dot" cx="12" cy="10" r="1.1" fill="currentColor" stroke="none"/><circle class="ic-dot" cx="15.5" cy="10" r="1.1" fill="currentColor" stroke="none"/></g>',
  'send':      '<line x1="22" y1="2" x2="11" y2="13"/><polygon points="22 2 15 22 11 13 2 9 22 2"/>',
  'stop':      '<rect x="5" y="5" width="14" height="14" rx="2" fill="currentColor" stroke="none"/>',
  'play':      '<polygon points="6 4 20 12 6 20 6 4" fill="currentColor" stroke="none"/>',
  'pause':     '<rect x="6" y="5" width="4" height="14" rx="1" fill="currentColor" stroke="none"/><rect x="14" y="5" width="4" height="14" rx="1" fill="currentColor" stroke="none"/>',
  'copy':      '<rect class="ic-front" x="9" y="9" width="13" height="13" rx="2"/><path class="ic-back" d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/>',
  'file-text': '<path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"/><polyline points="14 2 14 8 20 8"/><line class="ic-textline" x1="16" y1="13" x2="8" y2="13"/><line class="ic-textline" x1="16" y1="17" x2="8" y2="17"/>',
  'sun':       '<circle cx="12" cy="12" r="5"/><line x1="12" y1="1" x2="12" y2="3"/><line x1="12" y1="21" x2="12" y2="23"/><line x1="4.22" y1="4.22" x2="5.64" y2="5.64"/><line x1="18.36" y1="18.36" x2="19.78" y2="19.78"/><line x1="1" y1="12" x2="3" y2="12"/><line x1="21" y1="12" x2="23" y2="12"/><line x1="4.22" y1="19.78" x2="5.64" y2="18.36"/><line x1="18.36" y1="5.64" x2="19.78" y2="4.22"/>',
  'swap':      '<g class="ic-arrow-top"><polyline points="17 1 21 5 17 9"/><path d="M3 11V9a4 4 0 0 1 4-4h14"/></g><g class="ic-arrow-bot"><polyline points="7 23 3 19 7 15"/><path d="M21 13v2a4 4 0 0 1-4 4H3"/></g>',
});

// Mirrors browser/js/ui/icons.js.
export function icon(name, { size = 16, cls = '', sw = 2 } = {}) {
  const inner = ICONS[name];
  if (!inner) return '';
  const extra = cls ? ` ${cls}` : '';
  return `<svg class="ic ic-${name}${extra}" viewBox="0 0 24 24" width="${size}" height="${size}" ` +
    `fill="none" stroke="currentColor" stroke-width="${sw}" stroke-linecap="round" ` +
    `stroke-linejoin="round" aria-hidden="true" focusable="false">${inner}</svg>`;
}
