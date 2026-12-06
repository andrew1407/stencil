// Right-click menu on transcript rows: the pure model (chatRowMenu.js paints it).
import { icon } from '../../icons.js';
import { LOCAL_DESTINATION } from '../../../llm/generatedPictures.js';

const DESTINATION_ICON = Object.freeze({ local: 'monitor', server: 'server', host: 'peers' });

// llm-chat §14.2: the downloads first (a clip's video and current frame, §14.6), then the saves — plain local
// ones while only Locally is live, else each a submenu of the live destinations. No separator.
const DOWNLOADS = Object.freeze({
  picture: [{ what: 'picture', label: 'Download picture' }],
  clip: [{ what: 'video', label: 'Download video' }, { what: 'frame', label: 'Download current frame' }],
});
export const pictureMenuItems = (destinations = [], clip = false) => {
  const live = destinations.length ? destinations : [LOCAL_DESTINATION];
  const saves = [false, true].map((open) => {
    const it = { id: 'save', label: open ? 'Save image as project and open' : 'Save image as project', icon: open ? 'external' : 'save', open };
    if (live.length < 2) return { ...it, dest: live[0] };
    return { ...it, items: live.map((dest) => ({ id: 'save', label: dest.label, icon: DESTINATION_ICON[dest.kind], dest, open })) };
  });
  const downloads = DOWNLOADS[clip ? 'clip' : 'picture'].map((d) => ({ id: 'download', icon: 'download', ...d }));
  return [...downloads, ...saves];
};

// Styled as the projects modal's row menu (components/projects/projects.css aliases .chat-row-menu).
// renderChatLog stamps each row element with its log row (el._chatRow); user rows add Resend.
// `clip`: the picture the menu acts on is a clip (§14.6).
export const chatRowMenuItems = (row, { destinations = [], clip = false } = {}) => {
  if (!row || row.pending) return [];
  const items = [
    { id: 'copy', label: 'Copy message', icon: 'copy' },
    { id: 'insert', label: 'Insert into prompt', icon: 'pencil' },
  ];
  if (row.role === 'user') items.push({ id: 'resend', label: 'Resend', icon: 'send' });
  return row.role === 'assistant' && row.pictures?.length ? [...pictureMenuItems(destinations, clip), ...items] : items;
};

// The hover "…" trigger sits on the bubble corner facing the panel centre.
export const chatRowMenuButton = (row) => {
  if (!chatRowMenuItems(row).length) return null;
  const b = document.createElement('button');
  b.type = 'button';
  b.className = `chat-row-menu-btn chat-row-menu-btn-${row.role === 'user' ? 'left' : 'right'}`;
// Labelled, not aria-hidden (Chrome rejects hiding a focused element); mousedown is inert
// to keep text selections.
  b.setAttribute('aria-label', 'Message actions');
  b.tabIndex = -1;
  b.innerHTML = icon('more', { size: 13 });
  b.addEventListener('mousedown', (e) => e.preventDefault());
  return b;
};

// The jump pills float where a cut row parks its "…" and win the paint order, so the
// trigger lifts clear of them, or hides (desktop placeChatCardMore's "shift, else hide").
export const CHAT_ROW_MENU_JUMP_GAP = 6;

// How far `btn` must rise to clear every pill it overlaps; 0 when none touch it.
export const rowMenuLiftPx = (btn, pills = [], gap = CHAT_ROW_MENU_JUMP_GAP) => {
  if (!btn || !(btn.width > 0)) return 0;
  let lift = 0;
  for (const p of pills) {
    if (!p || !(p.width > 0 && p.height > 0)) continue;
    const overlapsX = btn.left < p.right && btn.right > p.left;
    const overlapsY = btn.bottom > p.top && btn.top < p.bottom;
    if (overlapsX && overlapsY) lift = Math.max(lift, Math.ceil(btn.bottom - p.top) + gap);
  }
  return lift;
};

// A short bubble has nowhere to lift the trigger to; the caller hides it instead.
export const rowMenuLiftFits = (row, btn, lift) => {
  if (!row || !btn || !(lift > 0)) return true;
  return btn.top - lift >= row.top;
};

// A right-click on text already selected in this row keeps the native menu.
export const selectionCoversRow = (rowEl, win = typeof window === 'undefined' ? null : window) => {
  const sel = win?.getSelection?.();
  if (!sel || sel.isCollapsed || !String(sel).trim()) return false;
  try { return sel.containsNode(rowEl, true); } catch { return false; }
};
