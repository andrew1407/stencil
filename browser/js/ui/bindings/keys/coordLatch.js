// Feeds the tooltip's coordinate latch (ui/tip/coordLatch.js): Ctrl/⌘ presses over the canvas, and
// everything that lets it go. Desktop twin: app/meta/HoverTipLatch.cpp.
const LATCH_KEYS = new Set(['Control', 'Meta']);

// A Ctrl/⌘ press waits the tip delay before the readout shows, so a double tap never flashes it.
export const pressWaits = (e, latch) => e.type === 'keydown' && LATCH_KEYS.has(e.key) && !latch.on;

export function wireCoordLatch(app, doc = document, win = window) {
  const latch = app.tooltip.coordLatch;
  const letGo = () => { if (latch.drop()) app.tooltip.hide(); };
  doc.addEventListener('keydown', (e) => {
    if (e.repeat) return;
    if (!LATCH_KEYS.has(e.key)) {
      if (e.key === 'Escape') letGo();
      else latch.chord();
      return;
    }
    if (latch.press(e.key, e.timeStamp) !== 'on') return;
    if (!(app.mouseOverCanvas && app.image)) latch.drop();
    else app.tooltip.refresh({ ctrlKey: e.ctrlKey, metaKey: e.metaKey, shiftKey: e.shiftKey, altKey: e.altKey });
  });
  doc.addEventListener('pointerdown', () => latch.chord(), true);
  doc.addEventListener('contextmenu', letGo, true);
  app.canvas.addEventListener('mouseleave', letGo);
  // Switching away delivers no keyup: a readout up for a held key goes too.
  win.addEventListener('blur', () => { latch.drop(); app.tooltip.hide(); });
}
