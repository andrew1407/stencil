// Print (Ctrl/⌘+P, or the browser's menu) gives one borderless sheet: the whole picture with its lines,
// as large as the chosen paper and layout allow; with no picture the page prints blank. The print
// stylesheet hides every other node and zeroes the margins (css/animations/responsive.css).
export const SHEET_ID = 'print-sheet';
const MAX_SIDE = 8192;    // backing px of the sheet's long side
// No @page size: one would hide the print dialog's paper and portrait/landscape choices.

// The sheet's backing size, at the overlay's density when it is finer; null with no picture.
export function printSize(canvasW, canvasH, overlayW = 0) {
  if (!canvasW || !canvasH) return null;
  const density = Math.max(1, overlayW / canvasW);
  const k = Math.min(density, MAX_SIDE / Math.max(canvasW, canvasH));
  return { w: Math.max(1, Math.round(canvasW * k)), h: Math.max(1, Math.round(canvasH * k)) };
}

const paint = (ctx, layers, size) => {
  for (const layer of layers) if (layer?.width && layer.height) ctx.drawImage(layer, 0, 0, size.w, size.h);
};

// A canvas, not an image, so a picture from another origin (a tainted canvas) still prints. Handed over
// as a finished bitmap: Chrome prints a 2d canvas by replaying its draw calls, which shrank a large one.
export function buildSheet(app, doc, Offscreen = globalThis.OffscreenCanvas) {
  const canvas = doc.getElementById('canvas');
  const overlay = doc.getElementById('canvas-overlay');
  const size = app?.image && canvas ? printSize(canvas.width, canvas.height, overlay?.width) : null;
  if (!size) return null;
  const sheet = doc.createElement('canvas');
  sheet.id = SHEET_ID;
  sheet.width = size.w;
  sheet.height = size.h;
  const off = Offscreen && new Offscreen(size.w, size.h);
  const shown = off && sheet.getContext('bitmaprenderer');
  const ctx = shown ? off.getContext('2d') : sheet.getContext('2d');
  if (!ctx) return null;
  paint(ctx, [canvas, overlay], size);
  if (shown) shown.transferFromImageBitmap(off.transferToImageBitmap());
  return { sheet, size };
}

// Builds the sheet before each print and drops it after; returns the teardown.
export function wirePrint(app, win = window, doc = document) {
  const drop = () => doc.getElementById(SHEET_ID)?.remove();
  const before = () => {
    drop();
    const built = buildSheet(app, doc);
    if (built) doc.body.appendChild(built.sheet);
  };
  win.addEventListener('beforeprint', before);
  win.addEventListener('afterprint', drop);
  return () => {
    win.removeEventListener('beforeprint', before);
    win.removeEventListener('afterprint', drop);
    drop();
  };
}
