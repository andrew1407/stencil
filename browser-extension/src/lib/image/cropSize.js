// The crop sized from a typed width or height: the aspect stays locked to the page, the side is
// clamped to [1, the largest that fits the picture], and the centre holds unless the box would
// leave the picture. Extension twin: src/lib/image/cropSize.js; desktop: CropDialog::setCropSide.
import { centeredCrop, moveCropClamped } from './cropGeometry.js';

// The biggest box of this aspect inside the picture: the fields' max.
export const cropSizeLimits = (aspectWoverH, imageW, imageH) => {
  const r = centeredCrop(imageW, imageH, aspectWoverH);
  return { width: r.width, height: r.height };
};

// `side` is 'width' or 'height'; a non-finite value leaves the box as it was.
export const sizeCropSide = (cur, side, value, aspectWoverH, imageW, imageH) => {
  const max = cropSizeLimits(aspectWoverH, imageW, imageH);
  if (!(max.width > 0) || !Number.isFinite(value)) return { ...cur };
  const v = Math.min(Math.max(value, 1), side === 'height' ? max.height : max.width);
  const width = side === 'height' ? v * aspectWoverH : v;
  const height = width / aspectWoverH;
  const cx = cur.x + cur.width * 0.5;
  const cy = cur.y + cur.height * 0.5;
  return moveCropClamped({ x: cx - width * 0.5, y: cy - height * 0.5, width, height }, 0, 0, imageW, imageH);
};
