// The transcript's per-message context menu. Message text is untrusted model output:
// labels/glyphs here are fixed strings, and the text itself only ever travels as DATA.
import { surfaceIn, surfaceOut, settleSurface, menuIn, menuAway, pointBox } from '../motion.js';

// Resend re-sends only the user's own turns.
export const msgMenuItems = (role) => [
  { id: 'copy',   label: 'Copy message',       icon: 'copy' },
  { id: 'insert', label: 'Insert into prompt', icon: 'pencil' },
  ...(role === 'user' ? [{ id: 'resend', label: 'Resend', icon: 'send' }] : []),
];

// The "⋯" trigger sits on the side facing the panel centre.
export const msgMenuBtnSide = (role) => (role === 'user' ? 'left' : 'right');

export const createMsgMenuButton = ({ doc, renderIcon = () => '', role }) => {
  const btn = doc.createElement('button');
  btn.type = 'button';
  btn.className = `msg-menu-btn ${msgMenuBtnSide(role)}`;
  // Labelled, not aria-hidden: a hidden clickable button trips Chrome's
  // focused-descendant check. mousedown stays inert so selections survive.
  btn.setAttribute('aria-label', 'Message actions');
  btn.tabIndex = -1;
  btn.innerHTML = renderIcon('dots');   // fixed glyph, never user data
  btn.addEventListener('mousedown', (e) => e.preventDefault());
  return btn;
};

// APPENDS on its own line, never replacing a half-written draft.
export const appendToPrompt = (inputEl, text) => {
  const cur = inputEl.value || '';
  inputEl.value = cur ? `${cur}\n${text}` : text;
  inputEl.focus();
};

export const clampMenuPosition = ({ x, y, size, viewport, margin = 6 }) => {
  const w = (size && size.width) || 0;
  const h = (size && size.height) || 0;
  if (x + w > viewport.width) x = Math.max(margin, viewport.width - w - margin);
  if (y + h > viewport.height) y = Math.max(margin, viewport.height - h - margin);
  return { left: Math.max(margin, x), top: Math.max(margin, y) };
};

// The jump pills win: a "…" under one rises clear of it by this many px, or hides where
// there is no room to — the desktop's placeChatCardMore and the browser's view.js.
export const CHAT_ROW_MENU_JUMP_GAP = 6;

// px `btn` must rise to clear every pill it overlaps; 0 when none touch it.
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

// A short bubble has nowhere to lift the trigger TO; the caller hides it instead.
export const rowMenuLiftFits = (row, btn, lift) => {
  if (!row || !btn || !(lift > 0)) return true;
  return btn.top - lift >= row.top;
};

// The click point relative to the clamped menu box, held inside it so a clamped-away
// menu still grows from its nearest edge.
export const menuTransformOrigin = ({ x, y, left, top, size }) => {
  const w = (size && size.width) || 0;
  const h = (size && size.height) || 0;
  const ox = Math.min(Math.max(x - left, 0), w);
  const oy = Math.min(Math.max(y - top, 0), h);
  return `${ox}px ${oy}px`;
};

// The menu's rows: an action closes the menu then runs; a lead entry with `children` is a hover
// flyout (the row menu's .submenu). A label is data, so it is set as text only.
const menuNodes = ({ doc, renderIcon, close }) => {
  const button = (item, run, cls = '') => {
    const btn = doc.createElement('button');
    btn.type = 'button';
    if (cls) btn.className = cls;
    const ic = doc.createElement('span');
    ic.className = 'ic';
    ic.innerHTML = renderIcon(item.icon);   // fixed glyph, never user data
    let label = doc.createTextNode(item.label);
    if (cls) {
      label = doc.createElement('span');
      label.className = 'submenu-label';
      label.textContent = item.label;
    }
    btn.append(ic, label);
    if (run) btn.addEventListener('click', () => { close(); run(); });
    return btn;
  };

  const leadNode = (entry, flip) => {
    if (!entry.children) return button(entry, entry.run);
    const wrap = doc.createElement('div');
    wrap.className = flip ? 'submenu open-left' : 'submenu';
    const head = button(entry, null, 'submenu-head');
    const caret = doc.createElement('span');
    caret.className = 'caret';
    caret.innerHTML = renderIcon('chevron-right');
    head.appendChild(caret);
    const fly = doc.createElement('div');
    fly.className = 'flyout';
    for (const child of entry.children) fly.appendChild(button(child, child.run));
    wrap.append(head, fly);
    return wrap;
  };

  return { button, leadNode };
};

// The caller appends `el` and owns outside-click / scroll dismissal; Escape is owned
// here. `actions` is a handler per item id, each receiving openFor's `target`.
export const createMsgMenu = ({ doc, renderIcon = () => '', actions = {} }) => {
  let openOrigin = null;
  const el = doc.createElement('div');
  el.className = 'action-menu chat-msg-menu';
  el.hidden = true;
  // A press must not clear a selection the user right-clicked on.
  el.addEventListener('mousedown', (e) => e.preventDefault());

  // Capture-phase so it wins over the dialog behind it; armed only while open.
  const onEscape = (e) => {
    if (e.key !== 'Escape') return;
    e.preventDefault();
    e.stopPropagation();
    close();
  };

  const close = () => {
    // Dusted out BEFORE it is hidden, while it can still be measured.
    if (!el.hidden && !menuAway(el, pointBox(openOrigin))) surfaceOut(el, openOrigin);
    else settleSurface(el);
    el.hidden = true;
    el.innerHTML = '';
    doc.removeEventListener?.('keydown', onEscape, true);
  };

  const { button, leadNode } = menuNodes({ doc, renderIcon, close });

  // `lead` entries go above the message's own (a pictured reply's saves).
  const openFor = (target, { x, y, viewport, lead = [] }) => {
    el.innerHTML = '';
    const flip = x > viewport.width / 2;
    for (const entry of lead) el.appendChild(leadNode(entry, flip));
    for (const item of msgMenuItems(target.role)) el.appendChild(button(item, () => actions[item.id]?.(target)));
    el.hidden = false;
    const size = { width: el.offsetWidth || 0, height: el.offsetHeight || 0 };
    const { left, top } = clampMenuPosition({ x, y, size, viewport });
    el.style.left = `${left}px`;
    el.style.top = `${top}px`;
    el.style.transformOrigin = menuTransformOrigin({ x, y, left, top, size });
    openOrigin = { x, y };
    if (!surfaceIn(el, openOrigin)) menuIn(el, pointBox(openOrigin));
    doc.addEventListener?.('keydown', onEscape, true);
  };

  return { el, openFor, close, isOpen: () => !el.hidden };
};
