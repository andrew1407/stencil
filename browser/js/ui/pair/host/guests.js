// The Host tab's connected guests, folded under their header: each a Connections-style row with
// its device, how it came in, what it may do (Viewer or Editor, §6b), its verification code and a trash
// button that disconnects that guest alone (contract §5 `bye removed`). Desktop twin: dialogs/pair/host/PairPeerList.cpp.
import { escapeHtml } from '../../base.js';
import { icon } from '../../icons.js';
import { tabLabel } from '../../../net/pair/rtc/tabs.js';
import { showRow, removeRow, wireFold, GUEST_ROW } from '../motion.js';
import { accessSelect, enhanceAccess } from './access.js';

const CODE_TIP = 'Verification code — this guest\'s Pairing window shows the same eight digits · If they differ, someone is between you: disconnect this guest';
const KIND = { rtc: 'WebRTC', loopback: 'this browser' };

const row = (p, name) => `<li class="connect-row pair-guest-row">`
  + '<span class="conn-status conn-status-connected" aria-hidden="true"></span>'
  + `<span class="pair-peer-name">${escapeHtml(name || 'Unnamed')}</span>`
  + `<span class="pair-kind">${escapeHtml(p.tabId ? 'tab of this browser' : (KIND[p.kind] || p.kind || ''))}</span>`
  + accessSelect(p.access, `data-access="${escapeHtml(p.id)}"`, name)
  + (p.verification ? `<strong class="pair-peer-code" data-title="${CODE_TIP}" aria-label="Verification code ${escapeHtml(p.verification)}">${escapeHtml(p.verification)}</strong>` : '')
  + `<span class="connect-actions"><button type="button" class="connect-disconnect danger btn-icon pair-peer-remove" data-remove="${escapeHtml(p.id)}" data-title="Disconnect this guest" aria-label="Remove ${escapeHtml(name || 'this guest')}">${icon('trash', { size: 15 })}</button></span></li>`;

export const wireGuests = (ctl, byId, tabNames = new Map()) => {
  const rows = new Map();   // guest id -> { li, sig }: what its row shows, its access aside
  let leaving = 0;   // rows still playing their leave: the header and list stay until the last is gone
  const list = byId('pair-guests');
  const head = byId('pair-guests-head');
  // One row per guest, kept while it stays: a guest comes and goes on the motion mode (user report), an access
  // change moves only its select, so an open access menu is never torn down.
  const syncRows = (peers, animate) => {
    const live = animate && !list.hidden && list.style.display !== 'none';
    for (const [id, r] of rows) {
      if (peers.some((p) => p.id === id)) continue;
      rows.delete(id);
      if (!live) { r.li.remove(); continue; }
      leaving += 1;
      removeRow(r.li, true, GUEST_ROW).then(() => { leaving -= 1; render(ctl.state, true); });
    }
    for (const p of peers) {
      const name = tabNames.has(p.tabId) ? tabLabel(tabNames.get(p.tabId)) : p.name;
      const sig = row({ ...p, access: '' }, name), had = rows.get(p.id);
      if (had && had.sig === sig) { const s = had.li.querySelector('select[data-access]'); if (s && s.value !== p.access) s.value = p.access; continue; }
      list.insertAdjacentHTML('beforeend', row(p, name));
      const li = list.lastElementChild;
      if (had) { had.li.replaceWith(li); showRow(li, true, false, 'flex', GUEST_ROW); } else showRow(li, true, live, 'flex', GUEST_ROW);
      enhanceAccess(li);
      rows.set(p.id, { li, sig });
    }
  };
  const render = (s = ctl.state, animate = false) => {
    const peers = s.role === 'host' && ctl.active ? s.peers : [];
    syncRows(peers, animate);
    const shown = peers.length > 0 || leaving > 0;
    showRow(head, shown, animate, 'flex', GUEST_ROW);
    byId('pair-guests-count').textContent = peers.length ? String(peers.length) : '';
    fold.sync(animate, shown);
  };
  const fold = wireFold(byId('pair-guests-fold'), list, () => render(ctl.state, true));
  list.addEventListener('change', (e) => {
    if (e.target.matches?.('select[data-access]')) ctl.setGuestAccess(e.target.dataset.access, e.target.value);
  });
  list.addEventListener('click', (e) => {
    const btn = e.target.closest('[data-remove]');
    if (btn) ctl.removeGuest(btn.dataset.remove);
  });
  return { render, reset: fold.collapse };
};
