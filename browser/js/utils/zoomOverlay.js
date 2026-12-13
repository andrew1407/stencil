// The DOM writers ZoomPan (core/zoom/pan.js) drives; #zoom-rect-overlay serves both the
// zoom-to-rect marquee and the rectangle being drawn.

export const updateZoomRectOverlay = (s, en) => {
  const overlay = document.getElementById('zoom-rect-overlay');
  if (!overlay || !s || !en) return;
  const x1 = Math.min(s.cssX, en.cssX);
  const y1 = Math.min(s.cssY, en.cssY);
  const w = Math.abs(en.cssX - s.cssX);
  const h = Math.abs(en.cssY - s.cssY);
  overlay.style.left = x1 + 'px';
  overlay.style.top = y1 + 'px';
  overlay.style.width = w + 'px';
  overlay.style.height = h + 'px';
  overlay.style.display = 'block';
};

export const hideZoomRectOverlay = () => {
  const overlay = document.getElementById('zoom-rect-overlay');
  if (overlay) overlay.style.display = 'none';
};

// The rectangle being drawn is the same box between its two corners.
export const updateRectDrawOverlay = updateZoomRectOverlay;

// The zoom-percent input, unless it is being edited.
export const setZoomInputValue = (percent) => {
  const el = document.getElementById('zoom-input');
  if (el && document.activeElement !== el) el.value = percent;
};
