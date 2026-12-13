import { core } from '../abi/stencilCore.js';
// Port of core/geometry/cropGeometry + cropSnap. A crop is a rect in ORIGINAL-image pixel space;
// the original is never modified, so moves/resizes/flips are lossless. Aspect is fixed to the
// page → corner-only resize. Public functions route to wasm when loaded, else the JS reference.

export const isLandscapeOrientationJS = (width, height) => width > height;

export const cropAspectJS = (pageWidth, pageHeight, landscape) => {
  const lo = Math.min(pageWidth, pageHeight);
  const hi = Math.max(pageWidth, pageHeight);
  if (lo <= 0 || hi <= 0) return 1;
  return landscape ? hi / lo : lo / hi;
};

export const centeredCropJS = (imageW, imageH, aspectWoverH) => {
  if (imageW <= 0 || imageH <= 0 || aspectWoverH <= 0)
    return { x: 0, y: 0, width: 0, height: 0 };
  let w = imageW;
  let h = w / aspectWoverH;
  if (h > imageH) {
    h = imageH;
    w = h * aspectWoverH;
  }
  return { x: (imageW - w) / 2, y: (imageH - h) / 2, width: w, height: h };
};

export const resizeCropFromCornerJS = (cur, corner, cursorX, cursorY, aspectWoverH, imageW, imageH, minSize = 16) => {
  if (aspectWoverH <= 0 || imageW <= 0 || imageH <= 0) return { ...cur };
  const movingLeft = corner === 0 || corner === 3;
  const movingTop = corner === 0 || corner === 1;
  const anchorX = movingLeft ? cur.x + cur.width : cur.x;
  const anchorY = movingTop ? cur.y + cur.height : cur.y;

  const dx = Math.max(0, movingLeft ? anchorX - cursorX : cursorX - anchorX);
  const dy = Math.max(0, movingTop ? anchorY - cursorY : cursorY - anchorY);
  let w = Math.max(dx, dy * aspectWoverH);

  const availW = movingLeft ? anchorX : imageW - anchorX;
  const availH = movingTop ? anchorY : imageH - anchorY;
  const maxW = Math.min(availW, availH * aspectWoverH);
  w = maxW < minSize ? maxW : Math.min(Math.max(w, minSize), maxW);
  const h = w / aspectWoverH;

  return {
    x: movingLeft ? anchorX - w : anchorX,
    y: movingTop ? anchorY - h : anchorY,
    width: w,
    height: h
  };
};

export const moveCropClampedJS = (cur, dx, dy, imageW, imageH) => {
  const maxX = Math.max(0, imageW - cur.width);
  const maxY = Math.max(0, imageH - cur.height);
  return {
    x: Math.min(Math.max(cur.x + dx, 0), maxX),
    y: Math.min(Math.max(cur.y + dy, 0), maxY),
    width: cur.width,
    height: cur.height
  };
};

export const cropResizeScaleJS = (oldWidth, newWidth) =>
  oldWidth > 0 ? newWidth / oldWidth : 1;

// Scale about the centre by `factor`: aspect kept, capped, floored at minSize.
export const scaleCropCenteredJS = (cur, factor, aspectWoverH, imageW, imageH, minSize = 16) => {
  if (factor <= 0 || cur.width <= 0 || cur.height <= 0 || aspectWoverH <= 0) return { ...cur };
  const cx = cur.x + cur.width * 0.5;
  const cy = cur.y + cur.height * 0.5;
  let w = cur.width * factor;
  let h = w / aspectWoverH;
  if (w < minSize) { w = minSize; h = w / aspectWoverH; }
  if (h < minSize) { h = minSize; w = h * aspectWoverH; }
  const maxHalfW = Math.min(cx, imageW - cx);
  const maxHalfH = Math.min(cy, imageH - cy);
  const wMax = Math.min(2 * maxHalfW, 2 * maxHalfH * aspectWoverH);
  if (wMax > 0 && w > wMax) { w = wMax; h = w / aspectWoverH; }
  let x = cx - w * 0.5;
  let y = cy - h * 0.5;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x + w > imageW) x = imageW - w;
  if (y + h > imageH) y = imageH - h;
  return { x, y, width: w, height: h };
};

// The Landscape/Portrait press is a width/height swap about the same centre, which already lands on
// aspectWoverH (a page's two aspects are exact reciprocals), so the user's framing carries over.
export const swapCropOrientationJS = (cur, aspectWoverH, imageW, imageH) => {
  if (cur.width <= 0 || cur.height <= 0 || aspectWoverH <= 0)
    return centeredCropJS(imageW, imageH, aspectWoverH);
  const cx = cur.x + cur.width * 0.5;
  const cy = cur.y + cur.height * 0.5;
  let w = cur.height;
  let h = cur.width;
  const maxHalfW = Math.min(cx, imageW - cx);
  const maxHalfH = Math.min(cy, imageH - cy);
  const wMax = Math.min(2 * maxHalfW, 2 * maxHalfH * aspectWoverH);
  if (wMax > 0 && w > wMax) { w = wMax; h = w / aspectWoverH; }
  let x = cx - w * 0.5;
  let y = cy - h * 0.5;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x + w > imageW) x = imageW - w;
  if (y + h > imageH) y = imageH - h;
  return { x, y, width: w, height: h };
};

export const cropChangeJS = (oldRect, newRect) => {
  const orientationChanged =
    isLandscapeOrientationJS(oldRect.width, oldRect.height) !==
    isLandscapeOrientationJS(newRect.width, newRect.height);
  return {
    orientationChanged,
    scale: orientationChanged ? 1 : cropResizeScaleJS(oldRect.width, newRect.width)
  };
};

// In place; crop-local rescale.
export const scaleLinePoints = (lines, scale) => {
  for (const line of lines)
    for (const p of line.points) {
      p.x *= scale;
      p.y *= scale;
    }
};

// Port of core::rotateCropRectQuarter: `r` lives in an imageW x imageH space, the turned
// image is imageH x imageW; `clockwise` rotates the picture right.
export const rotateCropRectQuarterJS = (r, imageW, imageH, clockwise) =>
  clockwise
    ? { x: imageH - (r.y + r.height), y: r.x, width: r.height, height: r.width }
    : { x: r.y, y: imageW - (r.x + r.width), width: r.height, height: r.width };

// In place; the box becomes boxH x boxW. Runs in JS in both builds, like scaleLinePoints.
export const rotateLinePointsQuarter = (lines, boxW, boxH, clockwise) => {
  for (const line of lines)
    for (const p of line.points) {
      const px = p.x;
      const py = p.y;
      if (clockwise) {
        p.x = boxH - py;
        p.y = px;
      } else {
        p.x = py;
        p.y = boxW - px;
      }
    }
};

// A left-right mirror inside a crop box boxW wide, in place. Twin: core::mirrorLinePoints.
export const mirrorLinePoints = (lines, boxW) => {
  for (const line of lines)
    for (const p of line.points) p.x = boxW - p.x;
};

// Integer pixels inside the (turned) original: each side Math.round-ed into [1, the image's
// side], then the origin moved inside. Twin: core::snapCropRect.
export const snapCropRectJS = (r, imageW, imageH) => {
  const width = Math.max(1, Math.min(Math.round(r.width), imageW));
  const height = Math.max(1, Math.min(Math.round(r.height), imageH));
  return {
    x: Math.max(0, Math.min(Math.round(r.x), imageW - width)),
    y: Math.max(0, Math.min(Math.round(r.y), imageH - height)),
    width,
    height,
  };
};

// One quarter-turn of an unturned originalW x originalH picture shown at `quarters`: the window
// follows into the turned space, snapped; the count wraps to 0..3. Twin: core::rotateEditQuarter.
export const rotateEditQuarterJS = (crop, quarters, originalW, originalH, clockwise) => {
  const odd = quarters % 2 !== 0;
  const iw = odd ? originalH : originalW;
  const ih = odd ? originalW : originalH;
  return {
    crop: snapCropRectJS(rotateCropRectQuarterJS(crop, iw, ih, clockwise), ih, iw),
    quarters: (((quarters + (clockwise ? 1 : -1)) % 4) + 4) % 4,
  };
};

// A left-right flip of the shown picture: the window reflects across the turned width, snapped,
// and the count negates; the caller toggles its mirror flag. Twin: core::mirrorEdit.
export const mirrorEditJS = (crop, quarters, originalW, originalH) => {
  const odd = quarters % 2 !== 0;
  const iw = odd ? originalH : originalW;
  const ih = odd ? originalW : originalH;
  return {
    crop: snapCropRectJS({ x: iw - crop.x - crop.width, y: crop.y, width: crop.width, height: crop.height }, iw, ih),
    quarters: ((-quarters % 4) + 4) % 4,
  };
};

export const isLandscapeOrientation = core.bind('isLandscapeOrientation', isLandscapeOrientationJS);

export const cropAspect = core.bind('cropAspect', cropAspectJS);

export const centeredCrop = core.bind('centeredCrop', centeredCropJS);

export const resizeCropFromCorner = core.bind('resizeCropFromCorner', resizeCropFromCornerJS);

export const moveCropClamped = core.bind('moveCropClamped', moveCropClampedJS);
export const scaleCropCentered = core.bind('scaleCropCentered', scaleCropCenteredJS);
export const swapCropOrientation = core.bind('swapCropOrientation', swapCropOrientationJS);

export const cropResizeScale = core.bind('cropResizeScale', cropResizeScaleJS);

export const cropChange = core.bind('cropChange', cropChangeJS);

export const rotateCropRectQuarter = core.bind('rotateCropRectQuarter', rotateCropRectQuarterJS);

export const snapCropRect = core.bind('snapCropRect', snapCropRectJS);

const rotateEditCrop = core.bind('rotateEditQuarter', rotateEditQuarterJS);

// The crop-local lines turn inside the OLD window (in place, JS in both builds), then the window.
export const rotateEditQuarter = (lines, crop, quarters, originalW, originalH, clockwise) => {
  rotateLinePointsQuarter(lines, crop.width, crop.height, clockwise);
  return rotateEditCrop(crop, quarters, originalW, originalH, clockwise);
};

const mirrorEditCrop = core.bind('mirrorEdit', mirrorEditJS);

// The crop-local lines mirror inside the window (in place, JS in both builds), then the window.
export const mirrorEdit = (lines, crop, quarters, originalW, originalH) => {
  mirrorLinePoints(lines, crop.width);
  return mirrorEditCrop(crop, quarters, originalW, originalH);
};
