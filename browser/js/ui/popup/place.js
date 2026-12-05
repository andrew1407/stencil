// Where a popup stands: beside a point, flipped to its other side where it would cross the window's edge, or
// under its anchor (above when there is no room below); a context menu clamps into the window instead. Pure.

// At `point`, flipped left or up past an edge `margin` px in, never nearer the window's top-left than `margin`.
export const flipAt = (point, size, view, margin = 8) => ({
  left: Math.max(margin, point.x + size.width > view.width - margin ? point.x - size.width : point.x),
  top: Math.max(margin, point.y + size.height > view.height - margin ? point.y - size.height : point.y),
});

// Its right edge on the anchor's, `gap` px below it, or above when it would cross the window's foot.
export const underAnchor = (anchor, size, view, gap = 6, margin = 8) => {
  const x = anchor.right - size.width;
  let y = anchor.bottom + gap;
  if (y + size.height > view.height - margin) y = anchor.top - size.height - gap;
  return { left: Math.max(margin, x), top: Math.max(margin, y) };
};

// At `point`, pushed back inside the window: `min` px off its top-left, `edge` px off its right and foot.
export const clampAt = (point, size, view, min = 4, edge = 6) => ({
  left: Math.max(min, Math.min(point.x, view.width - size.width - edge)),
  top: Math.max(min, Math.min(point.y, view.height - size.height - edge)),
});

// The popup's laid-out size and the window's, then `at(size, view)` written as its fixed position.
export const placePopup = (el, at) => {
  const size = { width: el.offsetWidth, height: el.offsetHeight };
  const view = { width: globalThis.window?.innerWidth ?? 0, height: globalThis.window?.innerHeight ?? 0 };
  const pos = at(size, view);
  el.style.left = `${pos.left}px`;
  el.style.top = `${pos.top}px`;
  return { ...pos, ...size };
};
