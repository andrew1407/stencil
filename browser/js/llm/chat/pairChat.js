// A pairing's shared chat over the app's one transcript (contracts/pair/pair-contract.md §6c): as host
// its rows go to the guests and their messages are answered in turn; as guest the host's transcript shows
// in place of its own, which is set aside and put back. Desktop twin: desktop/src/app/chat/ChatShare.cpp.
import { appendChatRow, chatLog, clearChatLog, onChatLog, removeChatRow, setChatEditGuard, setChatSendElsewhere,
  updateChatRow } from './session.js';
import { loadLlmSettings, serverBearerToken, withSessionKey } from '../settings.js';
import { probeProvider } from '../client.js';
import { onOwnProbe, setSharedAssistant, sharedAssistant } from './hostAssistant.js';
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { notify } from '../../utils/dom.js';
import { publish } from '../../eventBus/appBus.js';
import { CHAT_ATTACHMENTS_EVENT } from './controller.js';
import { GONE_PICTURE, guestPictures, hostPictures, outgoingPictures, rowPictures } from './pairPictures.js';
import { guestTurns } from './pairTurns.js';

const MAX_ENTRIES = PAIR.caps.maxChatEntries;
// What a viewer's own assistant turn says instead of changing anything (§6b).
export const viewerOwnNote = (host) => `You joined ${host || 'the host'} as a viewer, so nothing was changed — ask the host to make you an editor.`;

// An error row names the host's provider and endpoint: its words stay on the host (§6c).
const wire = (r, hostName, images) => ({ id: r.id, role: r.role === 'user' ? 'user' : 'assistant',
  text: r.error ? 'The host\'s assistant could not answer.' : String(r.text ?? ''),
  by: r.role === 'user' ? (r.by || hostName) : '', pending: !!r.pending, images });
// `images` is the very refs array hostPictures hands back while a row's pictures stand.
const sameEntry = (a, b) => !!a && a.role === b.role && a.text === b.text && a.by === b.by
  && a.pending === b.pending && a.images === b.images;

// As host: its rows out while it shares, guests' messages answered one at a time (llm/chat/pairTurns.js).
const hostSide = (app, ctl, probe, opts) => {
  let sharing = false;
  // §6c chatStatus: a check as sharing starts, then each of the panel's own probes.
  const tell = (p) => { if (sharing) ctl.chat?.status(!!p?.ok); };
  const check = () => probe().then(tell, () => tell(null));
  let sent = new Map();   // row id → the wire entry last sent
  let firstShared = 0, trimming = false;   // the first row id added while it shares
  const pics = hostPictures((type, bytes) => ctl.chat?.image(type, bytes) || '');
  const turns = guestTurns(app, ctl, () => sharing, opts);
  const entryOf = (r) => wire(r, ctl.displayName?.() || '', pics.of(r));
  const reshare = () => {
    const entries = chatLog().map(entryOf);
    sent = new Map(entries.map((e) => [e.id, e]));
    ctl.chat?.share(entries);
  };
  const sync = (s) => {
    const on = s.role === 'host' && s.status === 'hosting' && !!s.chatShare;
    turns.peersChanged();
    if (on === sharing) return;
    sharing = on;
    // §6c: nothing of the shared chat is saved with the project; a project opened meanwhile brings its own chat back.
    if (!on) { sent = new Map(); turns.drop(); ctl.chat?.share(null); pics.clear(); app.chatPersistence?.hold(false); return; }
    app.chatPersistence?.hold(true);
    firstShared = (chatLog().at(-1)?.id ?? 0) + 1;
    // Whether it has an assistant set up goes before the transcript carries it, so a guest shows no false red.
    ctl.chat?.status(loadLlmSettings().provider !== 'none');
    reshare();
    check();
  };
  // While it shares, what it adds is held to the last caps.maxChatEntries, as each guest shows them (§6c): the
  // oldest leave here too, never a row from before, which the project's saved chat keeps.
  const trim = (rows) => {
    const added = rows.filter((r) => r.id >= firstShared);
    for (const r of added.slice(0, Math.max(0, added.length - MAX_ENTRIES))) { sent.delete(r.id); removeChatRow(r.id); }
  };
  const offProbe = onOwnProbe(tell);
  const offLog = onChatLog((rows) => {
    if (!sharing || trimming) return;
    trimming = true;
    try { trim(rows); } finally { trimming = false; }
    pics.prune(rows);
    // A row gone (a clear) restarts every guest's transcript from what is left.
    if ([...sent.keys()].some((id) => !rows.some((r) => r.id === id))) return reshare();
    for (const r of rows) {
      const e = entryOf(r);
      if (!sameEntry(sent.get(e.id), e)) { sent.set(e.id, e); ctl.chat?.entry(e); }
    }
  });
  const offPost = ctl.onChatPost((post) => { if (sharing) turns.take(post); else post.done?.(); });
  const offChange = ctl.onChange(sync);
  return () => { offLog(); offPost(); offChange(); offProbe(); turns.drop(); if (sharing) app.chatPersistence?.hold(false); };
};

// While shared, a send goes to the host with this composer's staged pictures, which leave once the host took them.
const sendToHost = (ctl) => (text, { onResult, cleanup, controller } = {}) => {
  const staged = controller?.attachments || [];
  const taken = [...staged];
  const out = outgoingPictures(taken);
  return (out.error ? Promise.reject(new Error(out.error)) : ctl.postChat(text, out.images))
    .then(() => {
      for (const a of taken) { const at = staged.indexOf(a); if (at >= 0) staged.splice(at, 1); }
      if (taken.length) publish(CHAT_ATTACHMENTS_EVENT);
      return { ok: true, kind: 'shared', text: '', entry: { reply: '', results: [] } };
    })
    .catch((err) => {
      const said = out.error || `The host did not take the message — ${err.message}`;
      notify(said, 'fail');   // no row was added, so the panel alone would lose it silently
      return { ok: false, error: err, kind: out.error ? 'refused' : 'unreachable', text: said };
    })
    .then((res) => { onResult?.(res); return res; })
    .finally(() => cleanup?.());
};

// As guest: the host's transcript in place of its own, which is set aside and put back.
const guestSide = (app, ctl, budget) => {
  let mine = null;        // the rows set aside while the host's shows
  const ids = new Map();  // the host's entry id → this transcript's row id
  const picIds = new Map();   // the host's entry id → its pictures' ids
  // A picture dropped from what this guest holds shows as gone in every row that showed it.
  const dropped = (pic) => {
    for (const [entry, list] of picIds) {
      const at = list.indexOf(pic), row = at < 0 ? null : chatLog().find((r) => r.id === ids.get(entry));
      if (!row) continue;
      const [key, [gone]] = Object.entries(rowPictures(row.role, [{ gone: GONE_PICTURE }]))[0];
      updateChatRow(row.id, { [key]: (row[key] || []).map((p, i) => (i === at ? gone : p)) });
    }
  };
  const pictures = guestPictures((id) => ctl.chatPicture(id), { dropped, ...(budget ? { budget } : {}) });
  let fetching = 0, chain = Promise.resolve();   // entries wait in order while one's pictures are read
  const forgetAll = () => { ids.clear(); picIds.clear(); pictures.clear(); };
  const show = () => {
    // A row still waiting on its answer is left out: that answer lands on a cleared log, so it would wait forever.
    if (!mine) mine = chatLog().filter((r) => !r.pending).map(({ id, ...rest }) => rest);
    app.chatPersistence?.hold(true);
    setSharedAssistant({ host: ctl.state.peerName, ok: sharedAssistant()?.ok ?? null });   // a restart keeps what is known
    forgetAll();
    clearChatLog();
    // A surface's turn hooks still run: a send left "sending" refused the next as busy.
    setChatSendElsewhere(sendToHost(ctl));
  };
  const putBack = () => {
    if (!mine) return;
    const rows = mine;
    mine = null;
    forgetAll();
    setChatSendElsewhere(null);
    setSharedAssistant(null);
    clearChatLog();
    // A project opened meanwhile brings its own saved chat, where chats are saved; otherwise this editor's own rows return.
    if (!app.chatPersistence?.hold(false)) for (const r of rows) appendChatRow(r);
  };
  const take = (c, pics = []) => {
    if ('on' in c) return c.on ? show() : putBack();
    if (!mine) return;
    if ('ready' in c) return setSharedAssistant({ host: ctl.state.peerName, ok: c.ready });
    const { id, role, text, by, pending, images = [] } = c.entry;
    const row = { role, text, pending, ...(by ? { by } : {}), ...rowPictures(role, pics) };
    const now = images.map((p) => p.id);
    pictures.forget((picIds.get(id) || []).filter((p) => !now.includes(p)));
    picIds.set(id, now);
    if (ids.has(id)) return updateChatRow(ids.get(id), row);
    ids.set(id, appendChatRow(row).id);
    // A transcript is the host's last caps.maxChatEntries (§6c): past that the oldest shown leaves, its id with it.
    for (const [old, rowId] of ids) {
      if (ids.size <= MAX_ENTRIES) break;
      ids.delete(old);
      pictures.forget(picIds.get(old) || []);
      picIds.delete(old);
      removeChatRow(rowId);
    }
  };
  const offChat = ctl.onChat((c) => {
    if (!fetching && !c.entry?.images?.length) return take(c);
    fetching += 1;
    const read = async () => {
      try { take(c, mine ? await Promise.all((c.entry?.images || []).map((p) => pictures.read(p))) : []); } finally { fetching -= 1; }
    };
    chain = chain.then(read).catch(() => {});
  });
  const offChange = ctl.onChange((s) => { if (mine && s.status !== 'joined' && s.status !== 'joining') putBack(); });
  return () => { offChat(); offChange(); putBack(); setChatSendElsewhere(null); setSharedAssistant(null); forgetAll(); };
};

const ownProbe = (app) => probeProvider(withSessionKey(loadLlmSettings()), { getToken: (url) => serverBearerToken(app, url) });

// `probe`, `prepare` (a guest's posted pictures) and `budget` (the bytes a guest holds of the host's) are test seams.
export const wirePairChat = (app, ctl, { probe = () => ownProbe(app), prepare, budget } = {}) => {
  // A viewer guest's own assistant changes nothing on the host's project.
  setChatEditGuard(() => (ctl.viewing?.(app.remoteLink) ? viewerOwnNote(ctl.state.peerName) : ''));
  const offHost = hostSide(app, ctl, probe, prepare ? { prepare } : {});
  const offGuest = guestSide(app, ctl, budget);
  return () => { offHost(); offGuest(); setChatEditGuard(null); };
};
