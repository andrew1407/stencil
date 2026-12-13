// Opt-in per-project chat persistence (llm-contract.md §12).
// Glues the shared conversation to the IndexedDB chat store and, for server-linked projects,
// the server's `chat` file kind. OFF until the user opts in; temporary/incognito editors NEVER
// persist. Changes snapshot SYNCHRONOUSLY, keyed by the active project id at that instant (no
// debounce, so a switch cannot misfile a conversation), and write best-effort.
import {
  chatLog, onChatLog, appendChatRow, clearChatLog, sharedChatController, peekChatController, stopChatTurn,
} from './session.js';
import { planRunning } from './turn.js';
import { loadLlmSettings } from '../settings.js';
import { createChatStore, buildChatDoc, rowsToMessages, parseChatDoc, sanitizeChatMessages } from './store.js';

// What a shared chat (contracts/pair §6c) adds while held is never saved, even once the hold is released.
const sharedRows = (app) => {
  let before = null;   // the row ids there when the hold began
  let heldFor = null;  // the project open then
  const unsaved = new Set();
  return {
    get held() { return !!before; },
    // True when released with another project open than the one the hold began on.
    hold(on) {
      const now = app.storage?.activeId ?? null;
      if (on && !before) { before = new Set(chatLog().map((r) => r.id)); heldFor = now; }
      else if (!on && before) { for (const r of chatLog()) if (!before.has(r.id)) unsaved.add(r.id); before = null; return now !== heldFor; }
      return false;
    },
    // The rows to save; null while every row left is a shared one, so nothing saved is replaced by it.
    of(rows) {
      for (const id of unsaved) if (!rows.some((r) => r.id === id)) unsaved.delete(id);
      const kept = rows.filter((r) => !unsaved.has(r.id));
      return kept.length || !rows.length ? kept : null;
    },
  };
};

// §12.1 at the point of use: a shared document may have been written by a build that
// serialised MODEL history — never hand the model its own machinery back as user text.
const restore = (app, doc) => {
  const messages = sanitizeChatMessages(doc.messages);
  if (!messages.length) return;
  for (const m of messages) appendChatRow({ role: m.role, text: m.text });
  sharedChatController(app).seedHistory(messages);
};

export const createChatPersistence = ({
  app,
  store = createChatStore(),
  getSettings = loadLlmSettings,
  now = Date.now,
} = {}) => {
  let muted = 0;   // >0 while WE mutate the log (restore/clear)
  const shared = sharedRows(app);   // held while a pairing's shared chat shows (§6c)
  let writes = Promise.resolve();   // serialized writes; awaited by the test seam
  let opened = 0;   // counts projectOpened calls: a restore still loading when the next one starts is stale

  const enabled = () => getSettings().saveChats === true;

  // The §12.2 persistability gate for the ACTIVE editor.
  const activePersistableId = () => {
    const s = app.storage;
    if (!s || s.temporary || s.incognito || s.activeId == null) return null;
    return s.activeId;
  };

  // Server linkage for a project id (meta carries address/remoteId for linked rows).
  const serverFor = (id) => {
    const meta = app.storage?.store?.getMeta?.(id);
    if (!meta || !meta.address || !meta.remoteId) return null;
    const conn = app.connections?.get?.(meta.address);
    return conn ? { conn, remoteId: meta.remoteId } : null;
  };

  const pushServer = async (id, doc) => {
    const link = serverFor(id);
    if (!link) return;
    try { await link.conn.putFile(link.remoteId, 'chat', JSON.stringify(doc), { ext: 'json' }); }
    catch { /* best-effort — the local copy is the source of truth for this tab */ }
  };
  const deleteServer = async (id) => {
    const link = serverFor(id);
    if (!link) return;
    try { await link.conn.deleteFile(link.remoteId, 'chat'); }
    catch { /* best-effort */ }
  };
  const fetchServer = async (id) => {
    const link = serverFor(id);
    if (!link) return null;
    try {
      const blob = await link.conn.fetchFile(link.remoteId, 'chat');
      return parseChatDoc(await blob.text());
    } catch { return null; }   // 404 = no saved chat, network errors degrade the same
  };

  // Snapshot NOW, write async (serialized so a clear can't lose to a lagging save).
  const persistSnapshot = () => {
    const rows = shared.held ? null : shared.of(chatLog());
    const id = activePersistableId();
    if (muted || !rows || !enabled() || id == null) return;
    const messages = rowsToMessages(rows);
    writes = writes.then(async () => {
      if (!messages.length) {
        await store.remove(id);
        await deleteServer(id);
        return;
      }
      const doc = buildChatDoc(messages, now());
      await store.save(id, doc);
      await pushServer(id, doc);
    });
  };

  // Only meaningful when saving is on: with it off, the session-long conversation survives project switches.
  const swapIn = (id) => {
    if (!enabled() || shared.held) return Promise.resolve();
    muted++;
    const turn = ++opened;
    const swap = (async () => {
      const ctrl = id != null ? sharedChatController(app) : peekChatController(app);
      ctrl?.clearConversation();
      clearChatLog();
      if (id == null) return;
      const doc = (await store.load(id)) || (await fetchServer(id));
      if (!doc || !doc.messages?.length) return;
      // Switched again mid-load; back on this project, the newer restore is the one that lands.
      if (turn === opened && app.storage?.activeId === id) restore(app, doc);
    })();
    // Always unmute, even if the store throws mid-restore.
    return swap.finally(() => { muted--; });
  };
  // llm-contract §7: a project the user opens mid-turn stops that turn, as Stop does; the plan's own project ops go on.
  const projectOpened = (id) => { if (!planRunning()) stopChatTurn(); return swapIn(id); };

  // A whole-project copy takes its source's saved chat along, whatever the toggle says: the
  // document is the project's. `from` / `to` name a local id or a { conn, remoteId } server file.
  const readChat = async ({ id = null, conn = null, remoteId = null } = {}) => {
    if (id != null) return (await store.load(id)) || (await fetchServer(id));
    if (!conn) return null;
    try { return parseChatDoc(await (await conn.fetchFile(remoteId, 'chat')).text()); } catch { return null; }
  };
  const projectCopied = async (from, to = {}) => {
    const doc = await readChat(from);
    if (!doc || !doc.messages?.length) return false;
    if (to.id != null) await store.save(to.id, doc);
    if (to.conn) {
      try { await to.conn.putFile(to.remoteId, 'chat', JSON.stringify(doc), { ext: 'json' }); }
      catch { /* best-effort, as every server chat write */ }
    }
    return true;
  };

  const controller = {
    projectOpened, projectCopied, saving: enabled,
    hold: (on) => { if (!shared.hold(!!on) || !enabled()) return false; swapIn(app.storage?.activeId ?? null); return true; },
    // Stored chats are cleaned up with their projects REGARDLESS of the toggle —
    // a project that no longer exists must not leave its conversation behind.
    projectRemoved: (id) => store.remove(id),
    allProjectsCleared: () => store.clear(),
    // Test seam: resolves when every snapshot filed so far has been written.
    flush: () => writes,
  };

  onChatLog(persistSnapshot);
  return controller;
};

// Lands on `app.chatPersistence`, NOT `app.chat` — the panel publishes its scripting surface
// as `app.chat` first, and sharing the property would break stencil.prompt().
export const wireChatPersistence = (app, opts = {}) => {
  const chat = createChatPersistence({ app, ...opts });
  app.chatPersistence = chat;
  chat.projectOpened(app.storage?.temporary || app.storage?.incognito ? null : app.storage?.activeId ?? null);
  return chat;
};
