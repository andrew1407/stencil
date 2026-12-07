// The toolbar icon under a session skin: a page rasterizes the skin's favicon (lib/logo/accents.js faviconSvg) at the
// toolbar's sizes and stores the PNGs, which the service worker paints (lib/control/actionIcon.js); none stored, the
// worker's accent badge stands. A page decodes SVG; the worker cannot.
export const SKIN_ICON_KEY = 'stencil_action_icon';
export const SKIN_ICON_SIZES = Object.freeze([16, 32, 48]);
const SUPERSAMPLE = 4;   // drawn at 4x then downscaled, as the badge is, so a 16px mark keeps clean edges

const canvasOf = (doc, size) => Object.assign(doc.createElement('canvas'), { width: size, height: size });

// `svg` as one PNG data URL per toolbar size.
export const rasterizeIcon = async (doc, svg) => {
  const img = doc.createElement('img');
  img.src = `data:image/svg+xml,${encodeURIComponent(svg)}`;
  await img.decode();
  const out = {};
  for (const size of SKIN_ICON_SIZES) {
    const big = canvasOf(doc, size * SUPERSAMPLE), small = canvasOf(doc, size);
    big.getContext('2d').drawImage(img, 0, 0, big.width, big.height);
    const ctx = small.getContext('2d');
    ctx.imageSmoothingEnabled = true;
    ctx.imageSmoothingQuality = 'high';
    ctx.drawImage(big, 0, 0, size, size);
    out[size] = small.toDataURL('image/png');
  }
  return out;
};

let turn = 0;   // the newest call wins: a rasterize still decoding when the skin changes again is dropped
// Stores the skin's mark for the toolbar, or with no `svg` takes it away; best-effort, never throws.
export const syncSkinActionIcon = async (doc, svg) => {
  const store = globalThis.chrome?.storage?.local;
  if (!store) return;
  const mine = (turn += 1);
  try {
    if (!svg) { await store.remove(SKIN_ICON_KEY); return; }
    const icon = await rasterizeIcon(doc, svg);
    if (mine === turn) await store.set({ [SKIN_ICON_KEY]: icon });
  } catch (e) {
    console.warn('[stencil] could not store the skin toolbar icon:', e?.message);
  }
};
