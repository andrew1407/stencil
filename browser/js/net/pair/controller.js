// The app's pairing: hosting the ticked projects (the host's editor relinked through its own
// responder while it shows one), invites by code or to another tab, joining, and leaving back
// to plain local projects. The Pair window and stencil.pair both drive this one object.
// Desktop twin: desktop/src/app/pair/PairController.cpp.
import { Emitter } from '../../core/emitter.js';
import { publish, EVENTS } from '../../eventBus/appBus.js';
import { PairSession, endCodeOf } from './session.js';
import { entryOf, storeBacking } from './entries.js';
import { EditorLink } from './host/editorLink.js';
import { createInvite, answerInvite } from './rtc/invite.js';
import { CodeInvites } from './rtc/codeInvites.js';
import { TabRelay } from './rtc/tabs.js';
import { TabInvites } from './rtc/tabInvites.js';
import { deviceName } from './deviceName.js';
import { PairFollow } from './follow.js';
import { PairLinks } from './links.js';
import { dropStandIns, dropLateStandIn } from './guestEnd.js';
import { PairError } from './frames.js';
import { notify } from '../../utils/dom.js';
import { newEditor } from '../../core/launch/openFlow.js';
import { newGuestAccess } from '../../core/settings/pairAccess.js';

export class PairController {
  #app; #tabInvites; #codeInvites; #link; #offActive;
  #bus = new Emitter();
  #session = null;
  #leftHere = null;   // the session this side's own leave() ended
  #answer = null;     // a join waiting on its host: its answer's cancel
  #hosting = null;    // a host() still starting
  relay;
  chatShare = false;   // §6c: the host shares its assistant chat — off again once a pairing ends
  stun = '';
  verification = '';

  constructor(app, { RTCPeerConnectionImpl, BroadcastChannelImpl, name } = {}) {
    this.#app = app;
    this.rtc = { RTCPeerConnectionImpl };
    this.#codeInvites = new CodeInvites({
      hosting: () => this.#hostingNow(),
      guestLinks: () => this.#session?.guestLinks ?? 0,
      make: () => createInvite({ name: this.displayName(), stun: this.stun, ...this.rtc }),
      admit: (inv, link, verification, access) => {
        this.verification = verification;
        this.#session.addGuestLink(link, { secret: inv.secret, access });
        this.#changed();
      },
      changed: () => this.#changed(),
    });
    this.displayName = name ?? (() => deviceName());
    // Only this browser's own tabs see the open image's name, to tell its tabs apart.
    this.relay = new TabRelay({ BroadcastChannelImpl, name: () => app.imageBaseName || '' });
    this.relay.onOffer((offer) => this.#bus.emit('tabOffer', offer));
    this.#tabInvites = new TabInvites({ invite: () => this.invite(), relay: this.relay });
    this.links = new PairLinks(() => this.#session);
    this.#link = new EditorLink(app, () => this.#session);
    this.follow = new PairFollow({
      session: () => this.#session,
      activeId: () => app.activeProjectId,
      hasWork: () => !!app.image || app.activeProjectId != null,
      linkedTo: (address) => (app.remoteLink?.address === address ? String(app.remoteLink.remoteId) : null),
      share: (id) => this.#share(id),
      projectName: (id) => this.#session?.store?.project(id)?.name || '',
      confirm: (message, opts) => (app.confirm ? app.confirm(message, opts) : Promise.resolve(true)),
      open: (meta) => app.projectTransfer.openRemoteProject(meta),
      clear: () => { newEditor(app); app.updateButtons?.(); },
      late: (address) => dropLateStandIn(app, address),
      notify,
    });
    this.#offActive = app.tabs?.onActive?.(() => this.follow.lead());
  }

  onChange(cb) { return this.#bus.on('change', cb); }
  // Another tab's invite: { from, name, code, reply, decline } — the window asks the user.
  onTabOffer(cb) { return this.#bus.on('tabOffer', cb); }
  // As host: a guest joined, changed access or left (PairSession.onPeer).
  onPeer(cb) { return this.#bus.on('peer', cb); }
  onChat(cb) { return this.#bus.on('chat', cb); }   // §6c (llm/chat/pairChat.js), as a guest sees it
  onChatPost(cb) { return this.#bus.on('chatPost', cb); }
  setChatShare(on) { this.chatShare = !!on; this.#changed(); }
  get chat() { return this.#session?.chat ?? null; }   // §6c, as host: the shared chat, else null
  postChat(text, images) { return this.#session ? this.#session.postChat(text, images) : Promise.reject(new Error('not paired')); }
  chatPicture(id) { return this.#session ? this.#session.chatPicture(id) : Promise.reject(new Error('not paired')); }
  #changed() { this.#bus.emit('change', this.state); publish(EVENTS.pairChanged, this.state); this.#app.updateButtons?.(); }

  get state() {
    const s = this.#session;
    return {
      role: s?.role || '', status: s?.status || 'idle', address: s?.address || '', peerName: s?.peerName || '',
      peers: s?.peers || [], shared: s?.store?.ids || [], verification: this.verification, endCode: s?.endCode || '',
      follow: this.follow.on, access: s?.role === 'guest' ? s.access : 'edit', left: !!s && this.#leftHere === s,
      chatShare: this.chatShare,
    };
  }
  get active() { return !!this.#session?.active; }

  // A join still waiting on its host, or a host still starting, holds the place: a second would orphan its link.
  #newSession() {
    const starting = this.#session?.role && this.#session.status === 'idle';
    if (this.active || this.#answer || starting) throw new Error('already pairing — leave first');
    this.#session = new PairSession({ connections: this.#app.connections, name: this.displayName() });
    this.#session.onStatus((s) => {
      if (s.status === 'ended') { this.chatShare = false; this.#ended(); }
      if (s.status === 'joined') this.follow.joined();
      this.#changed();
    });
    this.#session.onFocus((f) => this.follow.follow(f));
    this.#session.onPeer((e) => this.#bus.emit('peer', e));
    this.#session.onChat((c) => this.#bus.emit('chat', c));
    this.#session.onChatPost((p) => this.#bus.emit('chatPost', p));
    return this.#session;
  }

  // Shares `ids` (default: the open project) and links the editor to the host's own responder; a
  // second call while one starts shares it.
  host(opts) {
    this.#hosting ??= this.#host(opts).finally(() => { this.#hosting = null; });
    return this.#hosting;
  }

  async #host({ ids } = {}) {
    const app = this.#app;
    const want = ids ?? (app.activeProjectId != null ? [app.activeProjectId] : []);
    const entries = (await Promise.all(want.map((id) => entryOf(app, id)))).filter(Boolean);
    const session = this.#newSession();
    await session.host({ entries, backing: storeBacking(app) });
    this.#link.relink(app.activeProjectId);
    this.#changed();
    this.follow.lead();
    return this.state;
  }

  async share(id) {   // rejects, sharing nothing, for a record over caps.maxRecordBytes (§6)
    if (!await this.#share(id)) throw new Error(`its details are over the ${this.#session.store.caps.maxRecordBytes} bytes a shared project may hold`);
    this.follow.lead({ share: false });
  }

  async #share(id) {   // false only when the host refused the record
    const entry = await entryOf(this.#app, id);
    if (!entry || this.#session?.role !== 'host') return true;
    const shared = this.#session.share(entry);
    if (shared) this.#link.relink(this.#app.activeProjectId);
    this.#changed();
    return !!shared;
  }

  unshare(id) {
    if (!this.#session?.unshare(id)) return;
    if (String(id) === String(this.#app.activeProjectId)) this.#link.unlink();
    this.#changed();
    this.follow.lead({ share: false });
  }

  // The editor opened a project: shared ones go through the responder, others stay local.
  projectOpened(id) {
    if (this.#session?.role === 'host' && this.active) this.#link.opened(id);
  }

  #hostingNow() { return this.#session?.role === 'host' && this.active; }

  // Open invites, offers still gathering and guests' links count against the guest cap (§8).
  get inviteRoom() { return this.#codeInvites.room; }
  get inviteTtl() { return this.#codeInvites.ttl; }   // ms an unanswered invite stays open
  set inviteTtl(ms) { this.#codeInvites.ttl = ms; }

  // A fresh invite code; `accept(answerCode)` lets that guest in. An answer that decodes spends it
  // (`spent`); one unanswered for `inviteTtl` ms is withdrawn (`expired`) and frees its place.
  async invite() {
    if (!this.#hostingNow()) await this.host();
    return this.#codeInvites.open();
  }

  // cancelTabInvite(tabId) takes it back while its offer gathers, waits for the answer or connects.
  inviteTab(tabId, access = newGuestAccess()) { return this.#tabInvites.open(tabId, access); }
  cancelTabInvite(tabId) { this.#tabInvites.cancel(tabId); }
  // A tab invite's guest access (§6b), changeable until that tab is welcomed.
  setTabInviteAccess(tabId, access) { this.#tabInvites.setAccess(tabId, access); }

  // Joining from an invite code: the answer code to send back resolves first; `joined` settles
  // once the host applied it and the hello was welcomed.
  async join(offerCode) {
    const session = this.#newSession();
    const waiting = this.#answer = { cancel: () => {} };   // the place, held while the answer gathers
    const free = (held) => { if (this.#answer === held) this.#answer = null; };
    const ans = await answerInvite(offerCode, { name: this.displayName(), stun: this.stun, ...this.rtc })
      .catch((err) => { free(waiting); throw err; });
    if (this.#answer !== waiting) { ans.cancel(); throw new Error('the join was called off'); }
    this.#answer = ans;
    this.verification = ans.verification;
    session.peerName = ans.hostName || '';   // named before the welcome, so a failed join says whom
    // A failure carries a close code; one that names none (a DOMException's numeric code too) is linkLost.
    const joined = ans.link.then((link) => session.join(link, { secret: ans.secret }))
      .catch((err) => { throw typeof err?.code === 'string' ? err : new PairError('linkLost', err?.message || 'the join failed'); });
    // Once linked the session owns the connection: `#answer` then names no join in waiting.
    joined.then(() => free(ans), (err) => { free(ans); ans.cancel(); if (session.status !== 'ended') session.fail(endCodeOf(err)); });
    this.#changed();
    return { code: ans.code, hostName: ans.hostName, verification: ans.verification, joined };
  }

  // A join that cannot start tells the inviting tab so, rather than leaving it to wait out its timeout.
  async acceptTabOffer(offer) {
    const r = await this.join(offer.code).catch((err) => { offer.decline(this.active); throw err; });
    offer.reply(r.code);
    return r.joined;
  }

  // The session first, so its bye leaves before an answer not yet linked is called off.
  leave() { this.#leftHere = this.#session; this.#session?.leave('leaving'); this.#answer?.cancel(); this.#answer = null; }
  removeGuest(id) { return this.#session?.removeGuest(id) ?? false; }
  // As a viewer guest, true while `link` is the host's (§6b): that editor offers no edit.
  viewing(link) {
    const s = this.#session;
    return s?.role === 'guest' && s.status === 'joined' && s.access === 'view' && !!link?.address && link.address === s.address;
  }
  // The host's user sets what a joined guest may do (§6b).
  setGuestAccess(id, access) { const ok = this.#session?.setGuestAccess(id, access) ?? false; if (ok) this.#changed(); return ok; }

  // As guest: the editor leaves the host's project for a fresh local one (a picture laid over it).
  leaveHostProject() { newEditor(this.#app); }

  #ended() {
    this.#link.unlink();
    this.#codeInvites.clear();
    this.verification = '';
    this.follow.reset();
    if (this.#session?.role === 'guest') dropStandIns(this.#app, this.links); else this.#app.updateProjectTitle?.();
    this.links.clear();
  }

  dispose() { this.leave(); this.relay.close(); this.#bus.clear(); this.#offActive?.(); this.follow.reset(); }
}
