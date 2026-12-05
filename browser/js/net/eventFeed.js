// One connection's live /ws events feed: its hello on open, project events in, and an unexpected drop
// redialled on a capped backoff (./redial.js) until a handshake holds or the credential is refused.
// The socket is injected, so `node --test` drives it without one. Desktop twin: LiveFeed.
import { Redial } from './redial.js';

// hooks: url() — the feed's ws URL, hello() — its first message, event(msg), lost() — it dropped unasked,
// handshake() — the redial's re-run, which opens the feed again once it holds.
export class EventFeed {
  #WS; #hooks;
  #ws = null;
  #closed = false;
  #resumed = false;     // a redial's socket: its open says what the feed missed while down
  #redial = new Redial(() => this.#reopen());

  constructor(WS, hooks) {
    this.#WS = WS;
    this.#hooks = hooks;
  }

  open() {
    if (!this.#WS) return; // no WebSocket (e.g. some test envs) — REST still works
    if (this.#closed) return;   // a redial's handshake that settled after close(): nothing owns this socket
    this.#drop();
    try {
      const ws = new this.#WS(this.#hooks.url());
      this.#ws = ws;
      ws.addEventListener('open', () => {
        this.#redial.opened();
        ws.send(JSON.stringify(this.#hooks.hello()));
        if (this.#resumed) { this.#resumed = false; this.#hooks.event({ type: 'feed-resumed' }); }
      });
      ws.addEventListener('message', (ev) => {
        let msg;
        try { msg = ev.json ?? JSON.parse(ev.data); } catch { return; }
        if (msg?.type === 'project-event') this.#hooks.event(msg);
      });
      ws.addEventListener('close', () => {
        if (this.#ws !== ws) return;   // a socket a later open() replaced
        this.#ws = null;
        if (!this.#closed) { this.#hooks.lost(); this.#redial.dropped(); }
      });
    } catch { /* events are best-effort; REST keeps working */ }
  }

  #reopen() {
    if (this.#closed) return;
    this.#resumed = true;
    this.#hooks.handshake().catch((err) => { if (!err?.expired && !this.#closed) this.#redial.dropped(); });
  }

  #drop() {
    const ws = this.#ws;
    this.#ws = null;
    try { ws?.close(); } catch { /* already closed */ }
  }

  close() {
    this.#closed = true;
    this.#redial.cancel();
    this.#drop();
  }
}
