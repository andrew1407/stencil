// Where the canvas tooltip's box stands for a pointer at (x, y), in client px, by the pointer it answers: beside and
// below a cursor, flipped where the view runs out; centred above a fingertip, so the lifting finger uncovers it, and
// below it where the top runs out. Desktop twin of the cursor half: CanvasTooltip.
export const SCREEN_EDGE_PX = 10;   // never nearer a viewport edge
const CURSOR_GAP_PX = 15;           // from the cursor's hotspot, right and down
const FINGER_GAP_PX = 32;           // from a touch point: clear of the fingertip's pad

const clampInto = (value, min, max) => Math.max(min, Math.min(value, max));

const placeBesideCursor = ({ width, height }, x, y, view) => {
  let left = x + CURSOR_GAP_PX;
  let top = y + CURSOR_GAP_PX;
  if (left + width > view.width) left = x - width - CURSOR_GAP_PX;
  if (top + height > view.height) top = y - height - CURSOR_GAP_PX;
  if (left < 0) left = SCREEN_EDGE_PX;
  if (top < 0) top = SCREEN_EDGE_PX;
  return { left, top };
};

const placeAboveFinger = ({ width, height }, x, y, view) => {
  const left = clampInto(x - width / 2, SCREEN_EDGE_PX, view.width - width - SCREEN_EDGE_PX);
  const above = y - height - FINGER_GAP_PX;
  if (above >= SCREEN_EDGE_PX) return { left, top: above };
  return { left, top: clampInto(y + FINGER_GAP_PX, SCREEN_EDGE_PX, view.height - height - SCREEN_EDGE_PX) };
};

export const TIP_POINTER = Object.freeze({ CURSOR: 'cursor', FINGER: 'finger' });

const PLACEMENTS = Object.freeze({
  [TIP_POINTER.CURSOR]: placeBesideCursor,
  [TIP_POINTER.FINGER]: placeAboveFinger,
});

export const placeTip = (box, x, y, view, pointer = TIP_POINTER.CURSOR) =>
  (PLACEMENTS[pointer] ?? placeBesideCursor)(box, x, y, view);
