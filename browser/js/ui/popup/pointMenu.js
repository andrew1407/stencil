// A toolbar icon's list opened at a point instead of under the icon: the icon dragged off the toolbar and
// released away opens its list there (bindings/controls/toolbarDrags.js), the same rows its double-click
// shows. Desktop twin: desktop/src/app/drag/ToolbarBuilderDrags.cpp.
const menus = new WeakMap();

// `openAt(point)` opens `trigger`'s list with its top-left corner on the point; `canOpen()` gates it.
export const setPointMenu = (trigger, { openAt, canOpen = () => true }) => {
  if (trigger && typeof openAt === 'function') menus.set(trigger, { openAt, canOpen });
};
export const pointMenuFor = (trigger) => menus.get(trigger) ?? null;

// The icon drag's hooks: refused while the list cannot open; released away, the list opens at the release.
export const pointMenuDragHooks = (trigger, find = pointMenuFor) => ({
  start: () => !!find(trigger)?.canOpen(),
  drop: (p) => find(trigger)?.openAt({ x: p.x, y: p.y }),
});
