// The Pairing window: host or join a serverless co-editing session (contracts/pair), backed by
// the app's one PairController — the object stencil.pair drives too.
import { StencilElement, hostTag, define, wireModalShell } from '../base.js';
import { pairModalInner } from './markup.js';
import { wirePeers, wireNotices, HOST_TAB } from './peers.js';
import { wireHostTab } from './hostTab.js';
import { wireJoinTab } from './joinTab.js';
import { wireGuests } from './host/guests.js';
import { gate } from './busy.js';
import { isStunAddress, isTurnAddress } from '../../net/pair/rtc/stun.js';
import { readTurnLogin, setTurnLogin, forgetTurnLogin } from '../../net/pair/rtc/turnLogin.js';
import { pairingOf } from '../../console/api/pairApi.js';
import { onNewGuestAccess } from '../../core/settings/pairAccess.js';
import { tabLabel } from '../../net/pair/rtc/tabs.js';
import { subscribe, EVENTS } from '../../eventBus/appBus.js';
import { openerOf } from '../modal/registry.js';
import { modalBoxEase } from '../motion/easeBoxHeight.js';
import { opensSoftKeyboard, notify } from '../../utils/dom.js';

// The Advanced tab's TURN relay: its address, username and password held for this session only
// (net/pair/rtc/turnLogin.js); the password field never shows a held one back. Returns its refresh.
const wireTurn = (byId) => {
  const [url, user, pass] = ['pair-turn', 'pair-turn-user', 'pair-turn-pass'].map(byId);
  const sync = () => {
    const t = readTurnLogin();
    if (t) { url.value = t.url; user.value = t.username; }
    pass.value = '';
    pass.placeholder = t ? 'Held for this session' : 'Password';
    gate(byId('pair-turn-forget'), !t, 'No relay login is held');
  };
  const hold = () => {
    const u = url.value.trim(), name = user.value.trim(), held = readTurnLogin();
    if (u && !isTurnAddress(u)) { notify('Not a TURN address; write it as turn:host or turn:host:port', 'fail'); return; }
    // The held password goes on only to the relay and login it was typed for.
    const credential = pass.value || (held?.url === u && held?.username === name ? held.credential : '');
    if (u && name && credential) setTurnLogin({ url: u, username: name, credential });
    if (readTurnLogin()) sync();
  };
  for (const f of [url, user, pass]) f.addEventListener('change', hold);
  byId('pair-turn-forget').addEventListener('click', () => { forgetTurnLogin(); url.value = ''; user.value = ''; sync(); });
  sync();
  return sync;
};

export class StencilPairModal extends StencilElement {
  static inner() { return pairModalInner(); }
  static template() { return hostTag('stencil-pair-modal', 'id="pair-modal-overlay" class="app-modal-overlay"', StencilPairModal.inner()); }

  wire(app) {
    const byId = (id) => this.$(id);
    const ctl = pairingOf(app);
    const tabNames = new Map();   // relay tab id (or HOST_TAB) -> the picture name this browser saw
    const peers = wirePeers(ctl, byId, tabNames);
    wireNotices(ctl, tabNames);
    const host = wireHostTab(app, ctl, byId, tabNames);
    const join = wireJoinTab(ctl, byId);
    const guests = wireGuests(ctl, byId, tabNames);
    let shell = null;
    const tabs = this.querySelector('stencil-tabs');
    // One pairing at a time: the tab of the role it holds stays, the impossible ones grey out.
    const roleTabs = (s) => {
      const hosting = s.role === 'host' && ctl.active, guest = s.role === 'guest' && ctl.active;
      const why = hosting ? 'This browser is hosting; disconnect first' : 'This browser has joined a host; disconnect first';
      for (const [name, off] of [['host', guest], ['join', hosting], ['advanced', guest]]) {
        gate(this.querySelector(`.oi-tab[data-tab="${name}"]`), off, why);
      }
      if (this.querySelector(`.oi-tab[data-tab="${tabs?.active}"]`)?.disabled) tabs.select(hosting ? 'host' : 'join');
    };
    // Rows come and go animated only in a window already up: opening shows it as it stands.
    const render = (s = ctl.state, animate = !!shell?.isOpen()) => {
      peers.render(s, animate); guests.render(s, animate); host.render(s, animate); join.render(s, animate); roleTabs(s);
    };
    const stun = byId('pair-stun');
    const turn = wireTurn(byId);
    stun.addEventListener('change', () => {
      const v = stun.value.trim();
      if (!v || isStunAddress(v)) ctl.stun = v;
      else notify('Not a STUN address; write it as stun:host or stun:host:port', 'fail');
      stun.value = ctl.stun;
    });
    const boxEase = modalBoxEase(this);   // the box eases between its tabs' heights, as Open Image's
    const fieldOf = (tab) => ({ join: byId('pair-offer-in'), advanced: stun, host: byId('pair-invites').querySelector('.pair-answer') })[tab] || null;
    this.addEventListener('tab-change', (e) => {
      const field = fieldOf(e.detail.tab);
      if (field && !opensSoftKeyboard(field)) field.focus();
    });
    shell = wireModalShell(this, openerOf('pair-modal-overlay'), byId('pair-close'), {
      onOpen: () => {
        stun.value = ctl.stun; turn(); host.followDefault();
        tabs?.select?.(ctl.state.role === 'guest' && ctl.active ? 'join' : 'host');   // the role's own tab, as a fresh window
        render(); host.refreshTabs(); boxEase.start();
      },
      onClose: () => { boxEase.stop(); host.reset(); guests.reset(); join.reset(); },   // the next opening starts fresh
      focusOnOpen: () => fieldOf(tabs?.active),
    });
    subscribe(EVENTS.pairChanged, () => render());
    onNewGuestAccess(() => host.followDefault());
    ctl.onTabOffer(async (offer) => {
      if (ctl.active) { offer.decline(true); return; }   // one pairing at a time
      const ok = await app.confirm?.(`“${tabLabel(offer.name)}” invites this tab to co-edit. Join?`,
        { title: 'Pairing invite', confirmLabel: 'Join', cancelLabel: 'Not now', fromAbove: true, signal: offer.signal });
      if (offer.signal?.aborted) { notify(`“${tabLabel(offer.name)}” withdrew its invite`, 'info'); return; }
      if (!ok) { offer.decline(); return; }
      tabNames.set(HOST_TAB, offer.name);
      ctl.acceptTabOffer(offer).catch(() => {});
    });
  }
}

define('stencil-pair-modal', StencilPairModal);
