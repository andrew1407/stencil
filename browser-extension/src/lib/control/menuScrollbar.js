// A drawn scrollbar for a capped menu. macOS renders its overlay bar only while the content is
// moving, so a list that scrolls read as one merely cut off; this one is there from the open.
// The thumb is a background LAYER placed by two custom properties, never a child: these menus
// address their rows as `children`. Canvas parity: ui/canvas/scrollbars.js.
// Byte-pinned to browser-extension/src/lib.
import { thumbMetrics } from './thumbMetrics.js';

const INSET_PX = 3;   // the track's margin from the menu's top and bottom edges
const ROOM_PX = '8px';   // the rows' extra right padding while a thumb shows: 3 inset + 6 thumb, less the 4 base

// Writes `--dd-sb-len` / `--dd-sb-pos` for the current scroll, or clears them when the menu
// fits — the layer is sized from them, so a list that fits draws nothing.
export const syncMenuScrollbar = (menu) => {
  if (!menu) return null;
  const track = menu.clientHeight - 2 * INSET_PX;
  const m = thumbMetrics(menu.clientHeight, menu.scrollHeight, menu.scrollTop, track);
  if (!m) {
    for (const k of ['--dd-sb-len', '--dd-sb-pos', '--dd-sb-room']) menu.style.removeProperty(k);
    return null;
  }
  menu.style.setProperty('--dd-sb-room', ROOM_PX);
  menu.style.setProperty('--dd-sb-len', `${m.len}px`);
  menu.style.setProperty('--dd-sb-pos', `${INSET_PX + m.pos}px`);
  return m;
};

// A list opens on its chosen row: one out of view is scrolled to the middle (offsetTop: the menu is its offset parent).
export const revealChosen = (menu) => {
  const row = menu?.querySelector?.('[aria-selected="true"]');
  if (!row || !(menu.clientHeight > 0)) return;
  const top = row.offsetTop, bottom = top + row.offsetHeight;
  if (top < menu.scrollTop || bottom > menu.scrollTop + menu.clientHeight)
    menu.scrollTop = Math.max(0, top - (menu.clientHeight - row.offsetHeight) / 2);
};

// Keeps the thumb with the content for as long as the menu is open, opened on its chosen row. Returns the detach.
export const attachMenuScrollbar = (menu) => {
  if (!menu) return () => {};
  if (menu.__ddSbOff) menu.__ddSbOff();
  revealChosen(menu);
  const onScroll = () => syncMenuScrollbar(menu);
  menu.addEventListener('scroll', onScroll, { passive: true });
  syncMenuScrollbar(menu);
  const off = () => {
    menu.removeEventListener('scroll', onScroll);
    for (const k of ['--dd-sb-len', '--dd-sb-pos', '--dd-sb-room']) menu.style.removeProperty(k);
    menu.__ddSbOff = null;
  };
  menu.__ddSbOff = off;
  return off;
};
