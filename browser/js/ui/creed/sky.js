// The creed page's moving sky (css/creed/ground.css): one fixed, clipped layer behind the app holding the simulated
// sea of light (sea.js), the fog, the horizon's glow and two sheets of rising motes, so nothing that moves can widen
// the page. The sheets (config/creed.json `motes.drift`) ride on it as `--cr-drift-motes`, drawn once and kept.
import { CREED, sheetUrl } from './rules.js';
import { startSea } from './sea.js';

export const SKY_CLASS = 'cr-sky';
const PARTS = ['cr-sky-fog', 'cr-sky-glow', 'cr-sky-rise', 'cr-sky-rise cr-sky-near'];
let driftUrl = null;
let worn = null;      // the one layer in the page, taken out by the next wear or the shed
let stopSea = null;   // its sea's frame loop and resize listener
let seaCanvas = null;

export const setCreedSky = (doc, on) => {
  stopSea?.();
  stopSea = null;
  worn?.remove?.();
  worn = seaCanvas = null;
  const body = doc?.body;
  if (!on || !body?.insertBefore || !doc.createElement) return;
  driftUrl ??= sheetUrl(CREED.motes.drift);
  const sky = doc.createElement('div');
  sky.className = SKY_CLASS;
  sky.setAttribute('aria-hidden', 'true');
  sky.style.setProperty('--cr-drift-motes', driftUrl);
  const sea = doc.createElement('canvas');
  sea.className = 'cr-sky-sea';
  sky.append(sea);
  seaCanvas = sea;
  for (const cls of PARTS) {
    const part = doc.createElement('div');
    part.className = cls;
    sky.append(part);
  }
  body.insertBefore(sky, body.firstChild);
  worn = sky;
  stopSea = startSea(doc, sea);
};

// An accent pick: the sea starts over in the new colours, the rest of the sky (all CSS) follows by itself.
export const retintCreedSky = (doc) => {
  if (!seaCanvas) return;
  stopSea?.();
  stopSea = startSea(doc, seaCanvas);
};
