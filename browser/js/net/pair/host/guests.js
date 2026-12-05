// The host's end of a pairing: each joining link's hello judged by its invite's secret, its
// requests answered by the responder, and every store event fanned out to every welcomed guest.
// Desktop twin: desktop/src/net/pair/host/PairHost.cpp.
import PAIR from '../../../../../common/config/pair.json' with { type: 'json' };
import { PairEndpoint } from '../endpoint.js';
import { PairError } from '../frames.js';
import { cleanName } from '../deviceName.js';
import { respond, viewerMay } from './responder.js';
import { isAccess, newGuestAccess } from '../../../core/settings/pairAccess.js';
import { SharedChat } from './sharedChat.js';
import { randomChars } from '../../../core/randomId.js';

export const newLinkId = () => randomChars(12);

const sameSecret = (a, b) => {
  const x = new TextEncoder().encode(String(a));
  const y = new TextEncoder().encode(String(b));
  let diff = x.length ^ y.length;
  for (let i = 0; i < Math.max(x.length, y.length); i++) diff |= (x[i] ?? 0) ^ (y[i] ?? 0);
  return diff === 0;
};

const FAILED = () => ({ status: 500, headers: { 'content-type': 'application/json' }, body: new TextEncoder().encode('{"code":"internal","message":"the host failed"}') });

export class PairHost {
  #store; #unsubStore; #onChange; #chat; #chatHandle = null;
  #guests = new Set();
  #focus = null;   // what guests follow (§6a): { projectId, name }, or null while the host leads none
  #pool = 0;       // bytes every guest's unfinished requests hold together (§4)
  #lastId = 0;
  linkId = newLinkId();

  constructor(store, { name = '', onChange = () => {}, onChat = () => {} } = {}) {
    this.#store = store;
    this.name = cleanName(name);
    this.#onChange = onChange;
    this.#chat = new SharedChat({
      guests: () => [...this.#guests].filter((g) => g.welcomed && !g.ep.closed && !g.own),
      send: (g, msg) => this.#send(g, msg), view: (g) => this.#view(g), onChat,
    });
    this.#unsubStore = store.onEvent((msg) => this.#broadcast(msg));
  }

  get store() { return this.#store; }
  // Welcomed guests, the host's own included.
  get guests() { return [...this.#guests].filter((g) => g.welcomed); }
  get linkCount() { return this.#guests.size; }
  // Links of guests but the host's own, welcomed or still awaiting their hello: each holds a place (§8).
  get guestLinks() { return [...this.#guests].filter((g) => !g.own).length; }
  get heldBytes() { return this.#pool; }

  // `secret` is the invite's, the one thing that lets a guest in (§5); `own` marks the host's own guest, always
  // an editor; `access` (§6b) is what the invite chose, or a function read as the guest is welcomed.
  addLink(link, { secret = '', own = false, access = newGuestAccess(), timing, caps } = {}) {
    const guest = { id: `g${++this.#lastId}`, link, welcomed: false, own, name: '', tokens: new Set(), nextEvent: 2, inflight: new Map(), ep: null, access, held: 0 };
    if (this.#guests.size >= PAIR.caps.maxGuests + 1) { link.close('tooManyGuests'); return null; }
    this.#guests.add(guest);
    const cap = { ...PAIR.caps, ...caps }.maxGuestBytes;
    const helloTimer = setTimeout(() => { if (!guest.welcomed) guest.ep.close('idle'); }, { ...PAIR.timing, ...timing }.helloTimeoutMs);
    guest.ep = new PairEndpoint(link, {
      role: 'host', caps, timing, admitted: () => guest.welcomed,
      // §4: a viewer's write is answered 403 with none of its body kept; what guests buffer and await is bounded.
      wanted: (head) => guest.own || guest.access !== 'view' || viewerMay(head),
      hold: own ? () => {} : (delta) => this.#hold(guest, delta, cap),
      backlogCap: own ? Infinity : cap,
      onMessage: (m) => { this.#onMessage(guest, m, secret).catch(() => guest.ep.close('linkLost')); },
      onClose: (code) => {
        clearTimeout(helloTimer);
        for (const ac of guest.inflight.values()) ac.cancelled = true;
        guest.inflight.clear();
        this.#pool -= guest.held;
        guest.held = 0;
        this.#guests.delete(guest);
        if (guest.welcomed) this.#changed({ type: 'left', guest: this.#view(guest), code });
      },
    });
    guest.helloTimer = helloTimer;
    return guest;
  }

  #view(g) { return { id: g.id, name: g.name, own: g.own, kind: g.link.kind, access: g.access }; }

  // A listener's error is the app's: it never stops a guest's message or another listener.
  #changed(e) { try { this.#onChange(e); } catch { /* listener error */ } }

  // §4: past the cap, the guest link holding the most closes `bodyTooLarge` — this one when none holds more.
  #hold(guest, delta, cap) {
    guest.held += delta;
    this.#pool += delta;
    if (delta <= 0 || this.#pool <= cap) return;
    let most = guest;
    for (const g of this.#guests) if (!g.own && g.held > most.held) most = g;
    if (most === guest) throw new PairError('bodyTooLarge');
    most.ep.close('bodyTooLarge');
  }

  async #onMessage(guest, m, secret) {
    if (m.type === 'hello') return this.#hello(guest, m.json, secret);
    if (m.type === 'cancel') { const r = guest.inflight.get(m.stream); if (r) r.cancelled = true; return; }
    if (m.type !== 'request') return;
    if (guest.inflight.size >= PAIR.caps.maxStreams) return guest.ep.close('tooManyStreams');
    const ticket = { cancelled: false };
    guest.inflight.set(m.stream, ticket);
    let res;
    // A request whose body was dropped is answered as the viewer's it was: made an editor since, it would store nothing.
    const asker = m.dropped ? { ...guest, access: 'view' } : guest;
    const removed = (projectId, kind) => this.#changed({ type: 'fileRemoved', guest: this.#view(guest), projectId, kind,
      project: this.#store.get(projectId)?.project.name ?? '' });
    try { res = await respond(this.#store, asker, { ...m.head, body: m.body }, this.#chat.hook, { removed }); } catch { res = FAILED(); }
    // A cancel, before or during the send, ends the stream with one empty FIN frame instead.
    if (!guest.ep.closed) {
      // The stream is free the moment its last frame leaves: the guest may open its next at once.
      await guest.ep.sendBody('response', m.stream, { status: res.status, headers: res.headers }, res.body,
        { cancelled: () => ticket.cancelled, sent: () => guest.inflight.delete(m.stream) }).catch(() => {});
    }
    guest.inflight.delete(m.stream);
  }

  async #hello(guest, hello, secret) {
    if (guest.welcomed) return guest.ep.close('badStream');
    if (hello.v !== PAIR.protocolVersion) return guest.ep.close('versionMismatch');
    guest.name = cleanName(hello.name);
    if (!secret && !guest.own) return guest.ep.close('refused');
    if (secret && !sameSecret(hello.secret ?? '', secret)) return guest.ep.close('badSecret');
    if (this.guests.filter((g) => !g.own).length >= PAIR.caps.maxGuests && !guest.own) return guest.ep.close('tooManyGuests');
    clearTimeout(guest.helloTimer);
    const chosen = typeof guest.access === 'function' ? guest.access() : guest.access;
    guest.access = guest.own ? 'edit' : isAccess(chosen) ? chosen : newGuestAccess();
    guest.welcomed = true;
    await guest.ep.sendJson('welcome', 0, { v: PAIR.protocolVersion, name: this.name, linkId: this.linkId, access: guest.access }).catch(() => {});
    if (guest.ep.closed) return;   // gone while welcomed: its `left` is already told
    if (this.#focus && !guest.own) this.#send(guest, { type: 'focus', ...this.#focus });
    if (this.#chat.shared && !guest.own) this.#chat.joined(guest);
    this.#changed({ type: 'joined', guest: this.#view(guest) });
  }

  #send(g, msg) {
    const stream = g.nextEvent;
    g.nextEvent += 2;
    g.ep.sendJson('event', stream, msg).catch(() => {});
  }

  #broadcast(msg, { own = true } = {}) {
    for (const g of this.#guests) if (g.welcomed && !g.ep.closed && (own || !g.own)) this.#send(g, msg);
  }

  // `{ projectId, name }` leads every guest there (projectId null: to an empty editor); null stops
  // leading, and a guest joining later is sent nothing.
  focus(f) {
    this.#focus = f ? { projectId: f.projectId ?? null, name: f.projectId == null ? '' : String(f.name ?? '') } : null;
    if (this.#focus) this.#broadcast({ type: 'focus', ...this.#focus }, { own: false });
  }

  // §6c, kept by SharedChat: the transcript, its pictures, its status and the guests' waiting messages.
  get chat() {
    const c = this.#chat;
    return (this.#chatHandle ??= Object.freeze({ share: (e) => c.share(e), entry: (e) => c.entry(e), status: (r) => c.status(r),
      image: (type, bytes) => c.image(type, bytes), picture: (id) => c.picture(id), get shared() { return c.shared; } }));
  }

  // The host's user sets what one guest may do (§6b): that guest alone is told. False for the host's own or an unknown word.
  setAccess(id, access) {
    const g = [...this.#guests].find((x) => x.id === id && !x.own);
    if (!g || !isAccess(access)) return false;
    if (g.access === access) return true;
    g.access = access;
    if (g.welcomed && !g.ep.closed) this.#send(g, { type: 'access', access });
    this.#changed({ type: 'access', guest: this.#view(g) });
    return true;
  }

  // The host's user ends one guest's link (contract §5): the pairing and every other guest go on.
  remove(id) {
    const g = [...this.#guests].find((x) => x.id === id && !x.own);
    g?.ep.close('removed');
    return !!g;
  }

  // Every link closed, the shared chat and its waiting messages dropped, the store's subscription gone.
  close(code = 'leaving') {
    for (const g of [...this.#guests]) g.ep.close(code);
    this.#guests.clear();
    this.#chat.close();
    this.#unsubStore?.();
    this.#unsubStore = null;
  }
}
