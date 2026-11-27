// The assistant's provider status: a cheap probe on open / after a settings change, shown as the
// dot on the "…" trigger plus its themed tooltip. Never blocks sending. Split out of panel.js.
import { probeProvider } from '../../llm/client.js';
import { loadLlmSettings, serverBearerToken, withSessionKey } from '../../llm/settings.js';
import { cacheProbe, probeStatusClass } from '../../llm/chat/probeCache.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { surfaceIn, surfaceOut, settleSurface } from '../motion/surface/surfaces.js';
import { rectCenter, TIP_DUST_IN_MS, TIP_DUST_OUT_MS, tipFallbackIn, tipFallbackOut } from '../motion/control/tips.js';
import { gearStatusRows, gearTipFootText, statusLine } from './geometry.js';
import { chatPopupOpen } from './row/chatRowMenu.js';
import { onSharedAssistant, reportOwnProbe, sharedProbe } from '../../llm/chat/hostAssistant.js';

// The status table a "…" trigger shows on hover or keyboard focus, fixed above it like #app-tooltip:
// `probe()` is read at every show, and `refresh()` re-renders it in place while it is up.
export function wireStatusTip(statusHost, probe) {
  if (!statusHost?.addEventListener) return { show() {}, hide() {}, refresh() {} };
  const gearTip = document.createElement('div');
  gearTip.className = 'chat-status-tip';
  document.body.appendChild(gearTip);
  const renderGearTip = () => {
    const now = probe();
    gearTip.textContent = '';
    const table = document.createElement('table');
    for (const r of gearStatusRows(now)) {
      const tr = document.createElement('tr');
      const th = document.createElement('th');
      th.textContent = r.label;
      const td = document.createElement('td');
      td.textContent = r.value;
      if (r.state) td.classList.add(`chat-status-${r.state}`);
      tr.append(th, td);
      table.appendChild(tr);
    }
    const foot = document.createElement('div');
    foot.className = 'chat-status-tip-foot';
    foot.textContent = gearTipFootText(now);
    gearTip.append(table, foot);
  };
  const placeGearTip = () => {
    const r = statusHost.getBoundingClientRect();
    const t = gearTip.getBoundingClientRect();
    const pad = 8;
    const x = Math.max(pad, Math.min(r.left + r.width / 2 - t.width / 2, window.innerWidth - t.width - pad));
    const above = r.top - t.height - pad;
    gearTip.style.left = `${Math.round(x)}px`;
    gearTip.style.top = `${Math.round(above >= pad ? above : r.bottom + pad)}px`;
  };
  // Dust in/out of the trigger on the none↔visible edge only, never on a live re-render.
  const gearTipDustPoint = () => rectCenter(statusHost);
  const show = () => {
    if (chatPopupOpen()) { hide(); return; }   // the open "…" menu covers it, and the tip drew over that (user report)
    const wasHidden = !gearTip.classList.contains('visible');
    renderGearTip();
    gearTip.classList.add('visible');
    placeGearTip();
    if (!wasHidden) return;
    if (!surfaceIn(gearTip, gearTipDustPoint(), { ms: TIP_DUST_IN_MS })) tipFallbackIn(gearTip, gearTipDustPoint());
  };
  const hide = () => {
    if (!gearTip.classList.contains('visible')) { settleSurface(gearTip); return; }
    // The fallback copies the tip, so it runs before the class goes; the dust takes its own picture either way.
    if (!surfaceOut(gearTip, gearTipDustPoint(), { ms: TIP_DUST_OUT_MS })) tipFallbackOut(gearTip, gearTipDustPoint());
    gearTip.classList.remove('visible');
  };
  // A click focuses the trigger and opens its menu, so `focus` would re-show the tip
  // pointerdown just hid; suppressed for that first click only.
  let suppressFocusTip = false;
  statusHost.addEventListener('pointerenter', show);
  statusHost.addEventListener('focus', () => {
    if (suppressFocusTip) { suppressFocusTip = false; return; }
    show();
  });
  statusHost.addEventListener('pointerleave', hide);
  statusHost.addEventListener('blur', () => { suppressFocusTip = false; hide(); });
  statusHost.addEventListener('pointerdown', () => { suppressFocusTip = true; hide(); });
  subscribe(EVENTS.chatPopup, () => { if (chatPopupOpen()) hide(); });   // a menu opened from the keyboard
  return { show, hide, refresh: () => { if (gearTip.classList.contains('visible')) show(); } };
}

// The "…" menu's status row (shown on touch screens alone, css/components/chat/touch.css): `probe` in one line.
export function paintStatusRow(row, probe) {
  if (!row) return;
  const { text, state, note } = statusLine(probe);
  row.textContent = '';
  const line = document.createElement('span');
  line.className = `chat-more-status-line chat-status-${state}`;
  line.textContent = text;
  row.append(line);
  if (!note) return;
  const why = document.createElement('span');
  why.className = 'chat-more-status-note';
  why.textContent = note;
  row.append(why);
}

export function createChatStatusTip({ app, statusDot, statusHost }) {
  const tokenFor = (url) => serverBearerToken(app, url);
  let lastProbe = null;
  const tip = wireStatusTip(statusHost, () => lastProbe);
  const hideGearTip = tip.hide;

  const setDotState = (state, probe) => {
    statusDot.className = `conn-status conn-status-${state}`;
    lastProbe = probe;
    paintStatusRow(statusHost?.parentElement?.querySelector('.chat-more-status'), probe);
    if (probe && !probe.shared) cacheProbe(loadLlmSettings(), probe);
    tip.refresh();
  };
  // A refresh requested mid-probe queues and re-runs once, so the dot reflects the latest settings.
  let probing = false;
  let reprobe = false;
  const refreshStatus = async () => {
    if (sharedProbe()) { setDotState(probeStatusClass(sharedProbe()), sharedProbe()); return; }
    if (probing) { reprobe = true; return; }
    probing = true;
    setDotState('connecting', null);
    try {
      const probe = await probeProvider(withSessionKey(loadLlmSettings()), { getToken: tokenFor });
      if (!sharedProbe()) setDotState(probeStatusClass(probe), probe);
      reportOwnProbe(probe);
    } finally {
      probing = false;
      if (reprobe) { reprobe = false; refreshStatus(); }
    }
  };
  subscribe(EVENTS.llmSettingsChanged, () => refreshStatus());
  onSharedAssistant(() => refreshStatus());

  return { refreshStatus, hideGearTip };
}
