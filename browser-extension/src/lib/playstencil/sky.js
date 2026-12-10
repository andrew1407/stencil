// The playstencil page's moving sky (lib/playstencil/ground.css): one fixed, clipped layer behind the page holding the
// ground's sheen and the wave's canvas (wave.js). Browser twin: js/ui/playstencil/sky.js, the whole file
// (tests/portParity.test.js).
import { startWave } from './wave.js';

export const SKY_CLASS = 'ps-sky';
let worn = null;      // the one layer in the page, taken out by the next wear or the shed
let stopWave = null;  // its wave's frame loop and resize listener
let waveCanvas = null;

export const setPlayStencilSky = (doc, on) => {
  stopWave?.();
  stopWave = null;
  worn?.remove?.();
  worn = waveCanvas = null;
  const body = doc?.body;
  if (!on || !body?.insertBefore || !doc.createElement) return;
  const sky = doc.createElement('div');
  sky.className = SKY_CLASS;
  sky.setAttribute('aria-hidden', 'true');
  const sheen = doc.createElement('div');
  sheen.className = 'ps-sky-sheen';
  const wave = doc.createElement('canvas');
  wave.className = 'ps-sky-wave';
  sky.append(sheen, wave);
  body.insertBefore(sky, body.firstChild);
  worn = sky;
  waveCanvas = wave;
  stopWave = startWave(doc, wave);
};

// An accent pick or a face swap: the wave is redrawn in the page's new colour, its phase the page clock's, so unbroken;
// the ground (all CSS) follows by itself.
export const retintPlayStencilSky = (doc) => {
  if (!waveCanvas) return;
  stopWave?.();
  stopWave = startWave(doc, waveCanvas);
};
