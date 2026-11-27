// One pairing as the app holds it: as host, the store, the responder's host and the host's own
// guest connection; as guest, the tunnel and its connection — each adopted into the
// ConnectionManager, all torn down by leave(). Desktop twin: desktop/src/net/pair/PairSession.cpp.
import { Emitter } from '../../core/emitter.js';
import { ServerConnection } from '../serverConnection.js';
import { loopbackPair } from './link.js';
import { PairHostStore } from './host/store.js';
import { PairHost } from './host/guests.js';
import { PairGuest } from './tunnel.js';
import { PairError } from './frames.js';
import { pictureOk } from './chat.js';
import { randomChars } from '../../core/randomId.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };

// The close code an error ends a pairing with: its own when it names one (§4), else `linkLost`.
export const endCodeOf = (err) => (PAIR.closeCodes.includes(err?.code) ? err.code : 'linkLost');

export class PairSession {
  #connections; #bus = new Emitter();
  #host = null; #own = null; #guest = null;   // as guest, the tunnel to the host
  #conns = new Set();
  #joined = null;       // as guest, the connection to the host
  #leaving = false;
  role = '';            // '' | 'host' | 'guest'
  status = 'idle';      // idle · hosting · joining · joined · ended
  peerName = '';
  address = '';
  endCode = '';
  access = 'edit';      // as guest, what the host lets it do (§6b)

  constructor({ connections, name = '', clientId = '' }) {
    this.#connections = connections;
    this.name = name;
    this.clientId = clientId || ('c_' + randomChars(8));
  }

  onStatus(cb) { return this.#bus.on('status', cb); }
  // As a guest, where the host's editor leads (contract §6a).
  onFocus(cb) { return this.#bus.on('focus', cb); }
  // As host, a guest came, changed access or went ({type, guest, code}); not while the whole pairing ends.
  onPeer(cb) { return this.#bus.on('peer', cb); }
  // §6c: as guest the host's shared chat ({on} | {entry}); as host a guest's message ({guest, text, images}).
  onChat(cb) { return this.#bus.on('chat', cb); }
  onChatPost(cb) { return this.#bus.on('chatPost', cb); }
  #set(status, extra = {}) {
    Object.assign(this, extra);
    this.status = status;
    this.#bus.emit('status', this);
  }

  get store() { return this.#host?.store ?? null; }
  get peers() {
    const guests = this.#host?.guests.filter((g) => !g.own) ?? [];
    return guests.map((g) => ({ id: g.id, name: g.name, kind: g.link.kind, verification: g.link.verification || '', tabId: g.link.tabId || '', access: g.access }));
  }
  // As host, links of guests welcomed or still awaiting their hello: each holds an invite's place (§8).
  get guestLinks() { return this.#host?.guestLinks ?? 0; }
  get active() { return this.status === 'hosting' || this.status === 'joining' || this.status === 'joined'; }

  #connection(guest) {
    const conn = new ServerConnection(guest.address, { fetchImpl: guest.fetchImpl, WebSocketImpl: guest.WebSocketImpl, clientId: this.clientId, timeoutMs: null });
    this.#conns.add(conn);
    return conn;
  }

  // Hosting starts with the shared entries ({record, layout, files}); the own guest's connection
  // is live in the manager when this resolves. A host that cannot start gives back all it took.
  async host({ entries = [], backing } = {}) {
    if (this.role) throw new Error('already pairing');
    this.role = 'host';
    try {
      const store = new PairHostStore({ backing, newId: backing?.newId });
      for (const e of entries) store.share(e);
      this.#host = new PairHost(store, { name: this.name, onChange: (e) => this.#peer(e), onChat: (p) => this.#bus.emit('chatPost', p) });
      const [a, b] = loopbackPair();
      this.#host.addLink(a, { own: true });
      this.#own = new PairGuest(b, { name: this.name, clientId: this.clientId, own: true });
      await this.#own.open();
      const conn = this.#connection(this.#own);
      await conn.handshake();
      if (this.#leaving || this.status === 'ended') { conn.close(); throw new Error('the pairing ended'); }
      this.#connections.adopt(conn);
      this.#own.onClose(() => this.leave('linkLost'));
      this.#set('hosting', { address: this.#own.address });
      return this.address;
    } catch (err) {
      this.leave(endCodeOf(err));
      throw err;
    }
  }

  #peer(e) {
    if (!this.#leaving && !e.guest?.own) this.#bus.emit('peer', e);
    this.#bus.emit('status', this);
  }

  // A joining link, let in by the invite's `secret`.
  addGuestLink(link, { secret = '', access } = {}) {
    if (this.role !== 'host' || !this.active) { link.close('refused'); return null; }
    return this.#host.addLink(link, { secret, access });
  }

  share(entry) { return this.#host?.store.share(entry); }
  unshare(id) { return this.#host?.store.unshare(id) ?? false; }
  removeGuest(id) { return this.#host?.remove(id) ?? false; }
  setGuestAccess(id, access) { return this.#host?.setAccess(id, access) ?? false; }
  focus(f) { this.#host?.focus(f); }
  shareChat(entries) { this.#host?.shareChat(entries); }
  chatEntry(e) { this.#host?.chatEntry(e); }
  chatStatus(ready) { this.#host?.chatStatus(ready); }
  get chatShared() { return !!this.#host?.chatShared; }
  chatImage(type, bytes) { return this.#host?.chatImage(type, bytes) ?? ''; }
  // As guest, a message to the host's shared chat (its entry comes back as an event), and one of its pictures.
  postChat(text, images = []) { return this.#joined ? this.#joined.postPairChat(text, images) : Promise.reject(new Error('not joined')); }
  // §6c: a picture the host would refuse is refused here too, and shown as gone.
  async chatPicture(id) {
    if (!this.#joined) throw new Error('not joined');
    const blob = await this.#joined.fetchPairChatImage(id);
    if (!pictureOk(blob.type, new Uint8Array(await blob.arrayBuffer()))) throw new Error('the host\'s picture could not be read');
    return blob;
  }

  // Joining a host: resolves once the tunnel's connection is live in the manager.
  async join(link, { secret = '' } = {}) {
    if (this.role) throw new Error('already pairing');
    this.role = 'guest';
    this.#set('joining');
    const guest = this.#guest = new PairGuest(link, { name: this.name, clientId: this.clientId, secret });
    guest.onClose((code) => this.leave(code));
    guest.onFocus((f) => this.#bus.emit('focus', f));
    guest.onAccess((access) => this.#set(this.status, { access }));
    guest.onChat((c) => this.#bus.emit('chat', c));
    try {
      const w = await guest.open();
      const conn = this.#connection(guest);
      await conn.handshake();
      // A leave during the handshake ends the join, never reads as one that worked.
      if (!this.active) { conn.close(); throw new PairError(this.endCode || 'leaving', 'the pairing ended while it joined'); }
      this.#connections.adopt(conn);
      this.#joined = conn;
      this.#set('joined', { peerName: w.name, address: guest.address, via: link.kind, access: guest.access });
      return this.address;
    } catch (err) {
      this.leave(endCodeOf(err));
      throw err;
    }
  }

  // Everything this pairing took is given back: connections, links, timers, the host's store.
  // A join whose link never arrived ends here, saying why: leave() has nothing to close on a session not yet begun.
  fail(code = 'linkLost') {
    if (this.role || this.status !== 'idle') return this.leave(code);
    this.#set('ended', { endCode: code });
    this.#bus.clear();
  }

  leave(code = 'leaving') {
    if (this.#leaving || this.status === 'ended' || (!this.role && this.status === 'idle')) return;
    this.#leaving = true;
    if (this.address) { try { this.#connections.disconnect(this.address); } catch { /* gone */ } }
    for (const c of this.#conns) c.close();
    this.#conns.clear();
    this.#guest?.close(code);
    this.#guest = null;
    this.#own?.close(code);
    this.#own = null;
    this.#host?.close(code);
    this.#host = null;
    this.#set('ended', { endCode: code });
    this.#bus.clear();
  }
}
