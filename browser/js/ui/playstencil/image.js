// The picture the playstencil word puts on the canvas (config/playstencil.json `image`): a blue wash, a soft highlight at its top
// right, the wave's ribbons and sparkles caught at one moment, and the word in white over it.
import { PLAYSTENCIL, WAVE, sparkleSeeds } from './rules.js';
import { paintWave } from './wave.js';
import { paintedBlob } from '../skin/scene.js';

const IMG = PLAYSTENCIL.image;

export const paintPlayStencilImage = (ctx) => {
  const { width: w, height: h } = IMG;
  const sky = ctx.createLinearGradient(0, 0, 0, h);
  for (const [color, at] of IMG.sky) sky.addColorStop(at, color);
  ctx.fillStyle = sky;
  ctx.fillRect(0, 0, w, h);
  const sheen = ctx.createRadialGradient(w * 0.8, 0, 0, w * 0.8, 0, w * 0.7);
  sheen.addColorStop(0, 'rgba(255, 255, 255, 0.3)');
  sheen.addColorStop(1, 'rgba(255, 255, 255, 0)');
  ctx.fillStyle = sheen;
  ctx.fillRect(0, 0, w, h);
  // The wave paints over a cleared layer, so it is drawn on its own canvas and laid over the wash.
  const layer = document.createElement('canvas');
  layer.width = w;
  layer.height = h;
  paintWave(layer.getContext('2d'), sparkleSeeds(WAVE.sparkles), '#ffffff', IMG.t, w, h, WAVE);
  ctx.drawImage(layer, 0, 0);
};

export const playStencilImageBlob = () => paintedBlob(IMG, paintPlayStencilImage, 'playstencil');
