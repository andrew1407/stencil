// The picture the vice word puts on the canvas (config/vice.json `image`): the city map in the shared samples
// (common/samples/vice/), fetched as it is; where it cannot be (offline before it was cached, the single-file build) a
// plain page of its sea, so the skin still opens.
import { VICE } from './rules.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = VICE.image;
export const MAP_URL = new URL(`../../../../common/${IMG.src}`, import.meta.url).href;

export const paintViceSea = (ctx) => {
  ctx.fillStyle = IMG.sea;
  ctx.fillRect(0, 0, IMG.width, IMG.height);
};

export const viceImageBlob = async (fetcher = globalThis.fetch) => {
  try {
    const res = await fetcher(MAP_URL);
    if (res?.ok) return await res.blob();
  } catch { /* no map: the sea alone */ }
  return paintedBlob(IMG, paintViceSea, 'vice');
};
