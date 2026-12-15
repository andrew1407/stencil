// Which toolbar icons drag, and what each does where it lands (js/ui/drag/): a window icon opens
// its window there, the chat docks or floats; rotate, flip, undo, redo, clear-all, the Points / Lines
// checks and fit preview over the canvas and apply when dropped on it; zoom − / + follow the
// pointer, and fit steps through them; copy, download, share and make-a-copy open their list where they
// land. Desktop twin: desktop/src/app/drag/DragWiring.cpp.
import { wireCanvasDrop, canvasFrame } from '../../drag/canvasDrop.js';
import { wireChatDrag } from '../../drag/chatDrag.js';
import { wireModalDrags } from '../../drag/modalDrag.js';
import { wireIconDrag, dropAnchor } from '../../drag/iconDrag.js';
import { pointMenuDragHooks } from '../../popup/pointMenu.js';
import { wireZoomDrag, wireFitDrag } from '../../drag/zoomDrag.js';
import { createDragPreview, PREVIEW } from '../../../core/app/dragPreview.js';

// A drop on the canvas fires these as their click does.
export const CANVAS_CLICK_IDS = Object.freeze(['rotate-left', 'rotate-right', 'flip-horizontal', 'undo', 'redo']);
// The checks a drop toggles, [input id, setting].
export const CANVAS_CHECKS = Object.freeze([['show-points', 'showPoints'], ['show-lines', 'showLines']]);
// Dropped away, these open their double-click list at the release point (popup/pointMenu.js).
export const MENU_DROP_IDS = Object.freeze(['copy-image', 'save-image', 'share-image', 'copy-project-btn']);
const CLICK_PREVIEWS = Object.freeze({ 'rotate-left': PREVIEW.turn(-1), 'rotate-right': PREVIEW.turn(1),
  'flip-horizontal': PREVIEW.flip(), undo: PREVIEW.history(-1), redo: PREVIEW.history(1) });

// The drop lands what the preview already shows: no quarter-turn or mirror flight replays it.
const still = (app, act) => () => {
  const { quarterTurn, mirrorFlip } = app;
  app.quarterTurn = app.mirrorFlip = null;
  try { act(); } finally { Object.assign(app, { quarterTurn, mirrorFlip }); }
};

// [id, what its drop on the canvas does, what hovering the canvas previews]: the eraser asks as its
// click does, the confirm growing from the release point.
export const canvasActs = (app, bar) => [
  ...CANVAS_CLICK_IDS.map((id) => [id, still(app, () => bar.$(id)?.click()), CLICK_PREVIEWS[id]]),
  ['clear-all-lines', (p) => app.clearAllLines({ openAnchor: p ? dropAnchor(p.x, p.y) : null }), PREVIEW.clearLines()],
];

const toggled = (key) => (app) => PREVIEW.setting(key, !app[key])(app);

// [id, its label (what drags), the canvas-drop options]: a drop clicks the box, hovering previews it toggled.
export const canvasChecks = (app, bar) => CANVAS_CHECKS.map(([id, key]) => {
  const box = bar.$(id);
  return [id, box?.closest?.('label') ?? null,
    { act: () => box.click(), preview: createDragPreview(app, toggled(key)), enabled: () => !box.disabled }];
});

// `bar` is the toolbar element, searched through its scoped `$`; `holds` the zoom buttons'
// setupHoldZoom handles. Returns the ids that took a drag.
export const wireToolbarDrags = (app, bar, holds = {}) => {
  if (typeof bar?.$ !== 'function') return [];
  const wired = [];
  const take = (id, handle) => { if (handle) wired.push(id); };
  const frame = () => canvasFrame(app);
  for (const [id, act, show] of canvasActs(app, bar)) {
    take(id, wireCanvasDrop(bar.$(id), { frame, act, preview: createDragPreview(app, show) }));
  }
  for (const [id, label, opts] of canvasChecks(app, bar)) {
    label?.addEventListener('selectstart', (e) => e.preventDefault());   // a drag off the label selects no text
    take(id, label && wireCanvasDrop(label, { frame, ...opts }));
  }
  take('chat-btn', wireChatDrag(bar.$('chat-btn'), () => app.chat));
  wired.push(...wireModalDrags(bar));
  for (const id of MENU_DROP_IDS) {
    const btn = bar.$(id);
    take(id, wireIconDrag(btn, pointMenuDragHooks(btn)));
  }
  const zoomIn = bar.$('zoom-in');
  const zoomOut = bar.$('zoom-out');
  take('zoom-in', wireZoomDrag(zoomIn, +1, app.zoomPan, holds.in));
  take('zoom-out', wireZoomDrag(zoomOut, -1, app.zoomPan, holds.out));
  take('zoom-fit', wireFitDrag(bar.$('zoom-fit'), app.zoomPan,
    { zoomIn, zoomOut, frame, preview: createDragPreview(app, PREVIEW.fit()) }));
  return wired;
};
