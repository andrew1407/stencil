// Chat panel geometry + gear tip text: pure, no DOM; the panel wires window.inner*.
import { clamp } from '../../utils/math.js';
import { popoverPosition } from '../tip/popover.js';
import { PROVIDER_LABELS } from '../../llm/client.js';
export const DOCKS = Object.freeze(['left', 'right', 'top', 'bottom', 'float']);

export const FLOAT_DEFAULT = Object.freeze({ x: 80, y: 80, w: 360, h: 440 });
export const DRAG_THRESHOLD_PX = 4;      // plain header clicks must not twitch the panel
export const DOCK_MIN_SIZE = 240;
export const DOCK_MAX_FRACTION = 0.8;    // docked panel never exceeds 80% of the viewport

export const FLOAT_MIN_W = 280;
export const FLOAT_MIN_H = 220;
export const clampFloatRect = (r, vw, vh) => {
  const w = clamp(Math.round(r?.w || FLOAT_DEFAULT.w), FLOAT_MIN_W, vw);
  const h = clamp(Math.round(r?.h || FLOAT_DEFAULT.h), FLOAT_MIN_H, vh);
  return {
    x: clamp(Math.round(r?.x || 0), 0, vw - w),
    y: clamp(Math.round(r?.y || 0), 0, vh - h),
    w,
    h,
  };
};

// The compact shape the toolbar icon's popover gestures open: floated small next to
// the icon, sized like the context-menu chat flyout.
export const COMPACT_CHAT_W = 340;
export const COMPACT_CHAT_H = 460;
export const compactChatRect = (anchor, vw, vh) => {
  const w = Math.min(COMPACT_CHAT_W, vw);
  const h = Math.min(COMPACT_CHAT_H, vh);
  const p = popoverPosition({ anchor, box: { width: w, height: h }, viewport: { width: vw, height: vh } });
  return clampFloatRect({ x: p.left, y: p.top, w, h }, vw, vh);
};

// Resize by dragging edge/corner `dir` (n|s|e|w|ne|nw|se|sw); the opposite edge stays anchored.
export const resizeFloatRect = (r, dir, dx, dy, vw, vh) => {
  let { x, y, w, h } = r;
  const right = x + w, bottom = y + h;
  if (dir.includes('e')) w = Math.min(Math.max(FLOAT_MIN_W, w + dx), vw - x);
  if (dir.includes('s')) h = Math.min(Math.max(FLOAT_MIN_H, h + dy), vh - y);
  if (dir.includes('w')) { w = Math.min(Math.max(FLOAT_MIN_W, w - dx), right); x = right - w; }
  if (dir.includes('n')) { h = Math.min(Math.max(FLOAT_MIN_H, h - dy), bottom); y = bottom - h; }
  return { x: Math.round(x), y: Math.round(y), w: Math.round(w), h: Math.round(h) };
};

// The float rect `r` moved so its top-left corner sits on (x, y), kept inside the viewport.
export const floatRectAt = (r, x, y, vw, vh) => clampFloatRect({ ...r, x, y }, vw, vh);

// Which edge a chat drag arms (common/fixtures/chat/dockZones.json): every band the cursor or the dragged window `win`
// ({x, y, w, h}, or null) overlaps; the one nearest the cursor, then its nearer edge (desktop dockZoneRule.hpp).
export const DOCK_ZONE_BAND = 72;
export const DOCK_SIDES = Object.freeze(['left', 'right', 'top', 'bottom']);
export const dockZoneFor = (win, x, y, vw, vh, band = DOCK_ZONE_BAND) => {
  const r = win ? [win.x, win.y, win.x + win.w, win.y + win.h] : [x, y, x, y];
  const edge = { left: x, right: vw - x, top: y, bottom: vh - y };
  const zone = { left: [0, 0, band, vh], right: [vw - band, 0, vw, vh], top: [0, 0, vw, band], bottom: [0, vh - band, vw, vh] };
  let best = null, bestGap = Infinity;
  for (const side of DOCK_SIDES) {
    const [x0, y0, x1, y1] = zone[side];
    const gap = Math.hypot(Math.max(x0 - x, 0, x - x1), Math.max(y0 - y, 0, y - y1));
    if (gap > 0 && (r[0] > x1 || r[2] < x0 || r[1] > y1 || r[3] < y0)) continue;
    if (best == null || gap < bestGap || (gap === bestGap && edge[side] < edge[best])) { best = side; bestGap = gap; }
  }
  return best;
};
// A drag with no window (the toolbar icon's): the band the point is in; corners take the nearest edge.
export const dockZoneAt = (x, y, vw, vh, band = DOCK_ZONE_BAND) => dockZoneFor(null, x, y, vw, vh, band);

// The gear's status tooltip is a table (.chat-status-tip); `state` colours the Status cell.
export const gearStatusRows = (probe) => {
  if (!probe) return [{ label: 'Status', value: 'Checking the configured LLM…', state: 'connecting' }];
  if (probe.shared) return sharedRows(probe);
  if (probe.provider === 'none') {
    return [
      { label: 'Provider', value: PROVIDER_LABELS.none },
      { label: 'Status', value: 'Assistant turned off — nothing is sent anywhere', state: 'error' },
    ];
  }
  const rows = [{ label: 'Provider', value: PROVIDER_LABELS[probe.provider] || probe.provider || '—' }];
  if (probe.url) rows.push({ label: 'Endpoint', value: probe.url.replace(/^https?:\/\//i, '') });
  rows.push({ label: 'Model', value: probe.model || 'server default' });
  rows.push(probe.ok
    ? { label: 'Status', value: `Connected${probe.detail ? ` — ${probe.detail}` : ''}`, state: 'ok' }
    : { label: 'Status', value: probe.detail || 'Unreachable', state: 'error' });
  return rows;
};

// A paired host's assistant answering here (contracts/pair §6c): whose it is and whether it is connected.
const sharedRows = ({ host, ok }) => [
  { label: 'Assistant', value: `${host || 'The host'}'s — shared over the pairing` },
  ok === null ? { label: 'Status', value: 'Waiting for the host to say…', state: 'connecting' }
    : ok ? { label: 'Status', value: 'Connected', state: 'ok' }
      : { label: 'Status', value: "The host's assistant is not connected", state: 'error' },
];

// The tooltip's facts in one line, for the "…" menu on a touch screen where no hover shows the tooltip;
// `note` says why Settings is greyed while a paired host's assistant answers here (contracts/pair §6c).
export const statusLine = (probe) => {
  if (!probe) return { text: 'Checking the assistant…', state: 'connecting', note: '' };
  if (probe.shared) {
    const word = probe.ok === null ? 'waiting for the host to say' : probe.ok ? 'connected' : 'not connected';
    return { text: `${probe.host || 'The host'}'s assistant — ${word}`, state: probe.ok === null ? 'connecting' : probe.ok ? 'ok' : 'error',
      note: "Shared over the pairing: its settings are the host's until it stops sharing" };
  }
  if (probe.provider === 'none') return { text: 'Assistant turned off', state: 'error', note: '' };
  const name = PROVIDER_LABELS[probe.provider] || probe.provider || 'Assistant';
  return { text: `${name} — ${probe.ok ? 'connected' : (probe.detail || 'unreachable')}`, state: probe.ok ? 'ok' : 'error', note: '' };
};

// The tooltip's footer lines, always ending with the click hint.
export const gearTipFootText = (probe) => {
  if (probe?.shared) return "The host's assistant answers here — its settings are the host's until it stops sharing";
  const lines = [];
  if (!probe || probe.provider === 'none' || probe.ok) { /* the table says it all */ }
  else {
    lines.push(`No LLM reachable${probe.url ? ` at ${probe.url}` : ''} — ${probe.provider === 'ollama' ? 'start Ollama or ' : ''}configure another provider.`);
  }
  lines.push('Click to configure the assistant');
  return lines.join('\n');
};

// Where the chat opens before anyone has placed it this session: along the top in a window taller than wide (a phone
// held upright, a narrow window), else docked left (user report). Desktop twin: the chat dock's opening side.
export const openingDock = (w = globalThis.innerWidth, h = globalThis.innerHeight) => (w > 0 && h > 0 && w < h ? 'top' : 'left');
