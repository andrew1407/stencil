// ── window.stencil.pair — serverless co-editing (contracts/pair) ──────────────
// Thin passes to the app's one PairController (net/pair/controller.js), the object the
// Pair window drives too, so console and window never diverge.
import { isStunAddress, isTurnAddress } from '../../net/pair/rtc/stun.js';
import { readTurnLogin, setTurnLogin, forgetTurnLogin } from '../../net/pair/rtc/turnLogin.js';
import { PairController } from '../../net/pair/controller.js';
import { wirePairChat } from '../../llm/chat/pairChat.js';
import { str } from '../coerce.js';
import { isAccess, newGuestAccess } from '../../core/settings/pairAccess.js';

const accessWord = (a) => {
  if (!isAccess(a)) throw new Error(`access must be 'edit' or 'view', not ${JSON.stringify(a)}`);
  return a;
};

export const pairingOf = (app) => {
  if (!app.pairing) {
    app.pairing = new PairController(app);
    wirePairChat(app, app.pairing);   // §6c, and a viewer's own assistant changing nothing (§6b)
  }
  return app.pairing;
};

export const createPairApi = ({ app, guard }) => {
  let stencil;
  let lastInvite = null;
  const ctl = () => pairingOf(app);

  const facade = guard({
    get status() { return ctl().state.status; },
    get role() { return ctl().state.role; },
    get address() { return ctl().state.address; },
    get peers() { return ctl().state.peers.map((p) => ({ ...p })); },
    get shared() { return [...ctl().state.shared]; },
    // As host: guests follow this editor (contract §6a); on unless turned off.
    get follow() { return ctl().follow.on; },
    set follow(on) { ctl().follow.on = !!on; },
    // As host: one assistant chat for this editor and every guest, answered here (contract §6c); off unless turned on.
    get shareChat() { return ctl().chatShare; },
    set shareChat(on) { ctl().setChatShare(on); },
    get verification() { return ctl().state.verification; },
    // As guest, what the host lets this tab do (contract §6b): 'edit' or 'view'.
    get access() { return ctl().state.access; },
    get stun() { return ctl().stun; },
    set stun(v) { const s = str(v ?? '').trim(); if (s && !isStunAddress(s)) throw new Error('stun must be stun:host or stun:host:port'); ctl().stun = s; },
    async host(ids) { await ctl().host(ids == null ? {} : { ids: [].concat(ids).map(String) }); return facade; },
    async share(id) { await ctl().share(String(id)); return facade; },
    unshare(id) { ctl().unshare(String(id)); return facade; },
    // The invite code to hand over; accept(answerCode) lets that guest in, as `access` (pair.json's default, a viewer).
    async invite(access = newGuestAccess()) {
      const level = accessWord(access);
      lastInvite?.cancel();   // only the newest can be accepted here: the one before gives its place back
      lastInvite = await ctl().invite();
      lastInvite.access = level;
      return lastInvite.code;
    },
    // As host, what joined guest `id` (from `peers`) may do from now on; false for no such guest.
    setAccess(id, access) { return ctl().setGuestAccess(str(id), accessWord(access)); },
    // As host, joined guest `id` (from `peers`) leaves alone (contracts/pair §5 `bye removed`); false for no such guest.
    remove(id) { return ctl().removeGuest(str(id)); },
    async accept(answerCode) {
      if (!lastInvite) throw new Error('no invite is waiting — call stencil.pair.invite() first');
      const inv = lastInvite;
      // A paste that does not decode leaves the invite open for a corrected one (contracts/pair §8).
      try { return await inv.accept(str(answerCode)); } finally { if (lastInvite === inv && (inv.spent || inv.expired)) lastInvite = null; }
    },
    // The answer code to send back to the host; the pairing opens once the host accepts it.
    async join(offerCode) { const r = await ctl().join(str(offerCode)); r.joined.catch(() => {}); return r.code; },
    tabs() { return ctl().relay.discover(); },
    inviteTab(tabId, access = newGuestAccess()) { return ctl().inviteTab(str(tabId), accessWord(access)); },
    leave() { lastInvite?.cancel(); lastInvite = null; ctl().leave(); return stencil; },
    // The relay's login is held for this session only; reading it back never shows the password.
    get turn() { const t = readTurnLogin(); return t ? { url: t.url, username: t.username, expiresAt: t.expiresAt } : null; },
    setTurn(url, username, password) {
      const u = str(url ?? '').trim();
      if (!isTurnAddress(u)) throw new Error('turn must be turn:host or turn:host:port');
      if (!str(username ?? '') || !str(password ?? '')) throw new Error('a TURN relay needs a username and a password');
      setTurnLogin({ url: u, username: str(username), credential: str(password) });
      return facade;
    },
    forgetTurn() { forgetTurnLogin(); return facade; },
  });

  const api = { get pair() { return facade; } };
  return { api, setFacade: (f) => { stencil = f; } };
};
