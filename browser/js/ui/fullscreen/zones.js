// The fullscreen hover zones: each edge band reveals its group (the strip at the top, the list at the right, and an
// unpinned chat docked at that edge with them), and the group stays while the pointer is on any of its members.
// A pinned chat beside the strip or the list holds them up without revealing them. Desktop twin: FullscreenMode::fsHoverTick.
import { wirePanelResizer } from '../bindings/panelResizer.js';
import { afterIconDrag } from '../drag/iconDrag.js';
import { CHAT_SURFACE_IN_MS } from '../motion/control/chatFx.js';
import { LEAVING_CLASS, makeFsPanel, panelDust, unionBox } from './panels.js';
import { AUTOHIDE_CLASS, VISIBLE_CLASS, chatEdge, syncFsTriggers } from './triggers.js';
import { fsEdgeReveal } from '../../core/settings/fsReveal.js';

// A drag out of a panel keeps it up until the drop; it then goes unless the pointer came back.
const leftUnlessDragging = (panel, hide) => (e) =>
  afterIconDrag(() => { if (!panel.matches?.(':hover')) hide(e); });

// Away (or leaving) while open and unpinned, the chat is inert: no focus, no tab stop and no screen reader reach
// into it while it is hidden. Its reveal lifts it, before the class, so a focus right after lands (revealAwayChat).
// Desktop twin: ChatFullscreen::setAway, where the away dock is hidden.
const freeChat = (chat) => chat.classList.contains(AUTOHIDE_CLASS) && chat.classList.contains('chat-open');
const syncInert = (chat) => {
  const c = chat.classList;
  chat.inert = freeChat(chat) && (!c.contains(VISIBLE_CLASS) || c.contains(LEAVING_CLASS));
};

// The chat as a revealed panel while it is unpinned: it comes and goes past the edge it is docked to. While its
// composer has the focus the pointer leaving never takes it; the hide waits, re-asked each grace, and goes once the
// focus has left (a send that moved it, Escape, a click elsewhere). Desktop twin: ChatFullscreen::composing.
const composing = (chat) => {
  const input = chat.querySelector?.('#chat-input');
  return !!input && document.activeElement === input;
};
const chatPanel = (chat, dust) => makeFsPanel({
  panel: chat, dock: () => chatEdge(chat)?.side ?? 'left', inMs: CHAT_SURFACE_IN_MS, dust, holds: () => composing(chat),
  before: (revealing) => { chat.inert = !revealing && freeChat(chat); },
  after: syncFsTriggers,
});

// The composer hotkey's way in while the chat is away (bindings/keys/hotkeyActions.js toggleChat): set by the live
// wiring, it brings the chat in from its edge and focuses the composer, true when it took the press.
let awayReveal = null;
export const revealAwayChat = () => !!awayReveal?.();

// Unpinned under the pointer or opened, the chat is on screen already; unpinned elsewhere or closed, away at once;
// moved, it left from its old edge (chat/dock.js) and waits for its new band; floated, it is arriving.
const followChat = (chat, panel) => {
  if (!chat || typeof MutationObserver === 'undefined') return () => {};
  let was = { hides: false, open: false, side: null };
  const seen = new MutationObserver(() => {
    const now = { hides: chat.classList.contains(AUTOHIDE_CLASS), open: chat.classList.contains('chat-open'),
      side: chatEdge(chat)?.side ?? null };
    const free = now.hides && now.open, wasFree = was.hides && was.open;
    if (free && !wasFree) {
      if (chat.matches?.(':hover') || !was.open) panel.adopt(); else panel.settle();
    } else if (!free && wasFree) {
      // Floated, it is mid-arrival out of the edge box it left (chat/dock.js): that flight is the move's own.
      if (now.open && !now.side) panel.forget(); else panel.settle();
    }
    else if (free && now.side !== was.side) panel.forget();
    was = now;
    syncInert(chat);
  });
  seen.observe(chat, { attributes: true, attributeFilter: ['class'] });
  return () => seen.disconnect();
};

// The away chat's hotkey reveal, and its inert state from the wiring on; the returned undo lets both go.
// In from its edge as its band brings it, it stays until the pointer has been on it and left. Mid-exit the press
// is taken and nothing comes back (makeFsPanel's show refuses a leaving panel); already up, it is not this press's.
const wireAwayChat = (chat, chatOne) => {
  if (!chat || !chatOne) return () => {};
  const reveal = () => {
    if (!freeChat(chat) || chatOne.isShown()) return false;
    chatOne.show();
    if (chatOne.isShown()) chat.querySelector('#chat-input')?.focus();
    return true;
  };
  syncInert(chat);
  awayReveal = reveal;
  return () => { if (awayReveal === reveal) awayReveal = null; chat.inert = false; };
};

export const wireFsZones = ({ el, panels, chat, dust = panelDust }) => {
  const { controls, points } = panels;
  const chatOne = chat ? chatPanel(chat, dust) : null;
  // Everything wired here, undone by the returned dispose (a re-wire runs it first, fullscreen/layer.js).
  const offs = [followChat(chat, chatOne)];
  const listen = (node, type, fn) => {
    if (!node) return;
    node.addEventListener(type, fn);
    offs.push(() => node.removeEventListener(type, fn));
  };
  const chatSide = () => chatEdge(chat)?.side ?? null;
  const unpinned = () => !!chatOne && chat.classList.contains(AUTOHIDE_CLASS);
  offs.push(wireAwayChat(chat, chatOne));
  const dispose = () => { for (const off of offs.splice(0)) off(); chatOne?.forget(); };
  // The panels an edge reveals, and an unpinned chat docked there with them.
  const group = (side) => [
    ...(side === 'top' ? [controls] : side === 'right' ? [points] : []),
    ...(unpinned() && chatSide() === side ? [chatOne] : []),
  ];
  // A group flies as one block: every member from the group's outer edge, on its edge panel's clock.
  const flightOf = (side) => () => {
    const g = group(side);
    return g.length > 1 ? { outer: unionBox(g.map((p) => p.el), side), inMs: g[0].ms } : null;
  };
  controls.setFlight(flightOf('top'));
  points.setFlight(flightOf('right'));
  chatOne?.setFlight(() => flightOf(chatSide())());
  const hold = (side) => (e) => { for (const p of group(side)) p.pause(e); };
  const release = (side) => (e) => { for (const p of group(side)) p.hide(e); };
  const on = (node, enter, leave) => { listen(node, 'mouseenter', enter); listen(node, 'mouseleave', leave); };
  // A band lies over the panels: under a pointer inside another shown one it is that panel's, held up, never this
  // edge's reveal (the strip came in from inside the list, the list from inside the strip). Clear of it, it reveals.
  const shownUnder = (side, e) => [controls, points, chatOne].filter((p) => p && p.isShown() && !group(side).includes(p)
    && ((r) => e.clientX >= r.left && e.clientX <= r.right && e.clientY >= r.top && e.clientY <= r.bottom)(p.el.getBoundingClientRect()));
  for (const side of ['top', 'right', 'left', 'bottom']) {
    let held = [];
    // Visuals ▸ Reveal panels at the edges, off: no band brings anything in.
    // `entering`: the band was just entered, which re-shows a member already up too (its hide called off, its copy fresh).
    const enter = (e, entering = false) => {
      const under = shownUnder(side, e);
      for (const p of held) if (!under.includes(p)) p.hide(e);
      held = under;
      for (const p of held) p.pause(e);
      if (!held.length && fsEdgeReveal()) for (const p of group(side)) if (entering || !p.isShown()) p.show(e);
    };
    const band = el(`fs-${side}-trigger`);
    on(band, (e) => { held = []; enter(e, true); }, (e) => {
      for (const p of held) p.hide(e);
      held = [];
      release(side)(e);
    });
    listen(band, 'mousemove', enter);
  }
  const strip = el('fs-controls-panel'), list = el('fs-points-panel');
  on(strip, hold('top'), leftUnlessDragging(strip, release('top')));
  on(list, hold('right'), leftUnlessDragging(list, release('right')));
  // A pinned chat holds the strip or the list it stands beside (only once they are up); an unpinned one is a member.
  on(chat, (e) => {
    const side = chatSide();
    if (unpinned()) hold(side)(e); else for (const p of group(side)) p.keep();
  }, leftUnlessDragging(chat, (e) => {
    const side = chatSide();
    for (const p of group(side)) if (unpinned() || p.isShown()) p.hide(e);
  }));

  // Drag sets --coord-panel-width (shared with normal mode for this page's life); the panel is
  // on the right, so dragging left widens it.
  const resizer = el('fs-panel-resizer');
  if (!resizer || !list) return { chat: chatOne, dispose };
  const drag = wirePanelResizer(resizer, list, { maxFactor: 0.86, onStart: hold('right'), onEnd: hold('right') });
  offs.push(drag.dispose);
  // The resizer sits just outside the panel's left edge, so moving onto it fires the panel's mouseleave.
  on(resizer, hold('right'), (e) => { if (!drag.isDragging()) release('right')(e); });
  return { chat: chatOne, dispose };
};
