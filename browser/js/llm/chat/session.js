// ── The app's ONE assistant conversation (llm-contract.md §7) ───────────
// The chat panel and the context-menu chat are two views of the SAME conversation: both go
// through the single controller this module memoizes per app, so history, attachments and
// the working-video binding stay continuous. Nothing here touches the DOM.
import { createChatController, chatBusyError, MAX_ATTACHMENTS, CHAT_ATTACHMENTS_EVENT } from './controller.js';
import { createLlmClient } from '../client.js';
import { loadLlmSettings, serverBearerToken, withSessionKey } from '../settings.js';
import { describeChatError, settledReplyText } from './reply.js';
import UI_STRINGS from '../../../../common/config/uiStrings.json' with { type: 'json' };
import { publish } from '../../eventBus/appBus.js';
import { mediaAdapters } from '../adapters/media.js';
import { projectAdapters } from '../adapters/project.js';
import { dialogAdapters } from '../adapters/dialog.js';
import { editorAdapters } from '../adapters/editor.js';
import { chatClearLock } from './hostAssistant.js';
export { uniqueProjectName, resolveProjectByName } from '../projectNames.js';
export { replyWithWarnings, EMPTY_REPLY_TEXT, settledReplyText, unreachableText, describeChatError, CHAT_TOAST_CHARS,
  SPOKEN_ECHO_CHARS, truncateForToast, spokenEcho, closedTurnToast } from './reply.js';

const CONTROLLERS = new WeakMap();

// The controller for `app`, created on FIRST USE so it captures the frozen window.stencil
// facade. `create` is a test seam; the first caller wins, every later caller shares.
export const sharedChatController = (app, { create = createChatController } = {}) => {
  let controller = CONTROLLERS.get(app);
  if (!controller) {
    controller = create({
      stencil: typeof window !== 'undefined' ? window.stencil : undefined,
      getClient: () => createLlmClient({
        settings: withSessionKey(loadLlmSettings()),
        getToken: (url) => serverBearerToken(app, url),
      }),
      ...mediaAdapters(app),
      ...projectAdapters(app),
      ...dialogAdapters(app),
      ...editorAdapters(app),
    });
    CONTROLLERS.set(app, controller);
  }
  return controller;
};

// The controller if one already exists — never creates it: a caller that only reads state
// (the panel's attachment row on first paint) must not force it before the facade is frozen.
export const peekChatController = (app) => CONTROLLERS.get(app) || null;

// Test seam: forget the memoized controller for `app`.
export const forgetChatController = (app) => CONTROLLERS.delete(app);

// One conversation ⇒ ONE visible transcript, so a surface opened later renders the history.
// Rows are data only (the DOM lives in ui/chat/view.js); `text` is always rendered as textContent.
const chatRows = [];
const chatRowListeners = new Set();
let chatRowSeq = 0;

export const chatLog = () => chatRows;
// Subscribe to every change; returns an unsubscribe function.
export const onChatLog = (fn) => { chatRowListeners.add(fn); return () => chatRowListeners.delete(fn); };
const emitChatLog = () => { for (const fn of [...chatRowListeners]) fn(chatRows); };

export const appendChatRow = (row) => {
  const entry = { id: ++chatRowSeq, ...row };
  chatRows.push(entry);
  emitChatLog();
  return entry;
};
export const updateChatRow = (id, patch) => {
  const row = chatRows.find((r) => r.id === id);
  if (row) Object.assign(row, patch);
  emitChatLog();
  return row;
};
// One row leaves, the rest stay as they are (a shared transcript's oldest, past its cap); false when it is not there.
export const removeChatRow = (id) => {
  const at = chatRows.findIndex((r) => r.id === id);
  if (at < 0) return false;
  chatRows.splice(at, 1);
  emitChatLog();
  return true;
};
// A fresh conversation (the panel's Clear) empties the visible transcript everywhere.
export const clearChatLog = () => {
  chatRows.length = 0;
  emitChatLog();
};
// The question a clear asks, a click on Clear history or a plan's clearChat (adapters/dialog.js).
export const CLEAR_CHAT_QUESTION = UI_STRINGS.chat.clearQuestion;
export const CLEAR_CHAT_CONFIRM = Object.freeze({ title: UI_STRINGS.chat.clearTitle, danger: true, confirmIcon: 'trash' });
// The ONE clear-conversation path: controller state, the transcript (its §12 saved copy with it) and the composer
// chips. '' once cleared; while a paired host's transcript shows (contracts/pair §6c), why it was not.
export const clearSharedConversation = (app) => {
  const why = chatClearLock();
  if (why) return why;
  peekChatController(app)?.clearConversation();
  clearChatLog();
  publish(CHAT_ATTACHMENTS_EVENT);
  return '';
};
// A clear's whole flow: why it cannot run, said before anything is asked; the app's confirm; the clear.
// '' once cleared, CLEAR_CHAT_DECLINED turned down (or `mayClear` no longer holds once answered), else why not.
export const CLEAR_CHAT_DECLINED = 'clear canceled';
export const confirmClearConversation = async (app, mayClear = () => true) => {
  const why = chatClearLock();
  if (why) return why;
  if (!(await app.confirm(CLEAR_CHAT_QUESTION, CLEAR_CHAT_CONFIRM)) || !mayClear()) return CLEAR_CHAT_DECLINED;
  return clearSharedConversation(app);
};
// Test seam: drop the rows AND the subscribers.
export const resetChatLog = () => {
  chatRows.length = 0; chatRowListeners.clear(); turnEnds.clear(); chatRowSeq = 0; turnInFlight = false;
  peerTurn = false; turnStop = null;
};

// Why this editor's own turns may change nothing now ('' when they may, contracts/pair §6b), and where a paired
// guest's turns go instead while a host's shared chat shows (§6c) — both set by llm/chat/pairChat.js.
let editGuard = () => '';
let sendElsewhere = null;
export const setChatEditGuard = (fn) => { editGuard = typeof fn === 'function' ? fn : () => ''; };
export const setChatSendElsewhere = (fn) => { sendElsewhere = typeof fn === 'function' ? fn : null; };

// One conversation, one turn: runLoggedChatTurn owns this single flag, so every entry point
// reads the same truth and cannot start a second turn on the same log.
let turnInFlight = false;
// The running turn's Stop, and whether it answers a paired guest (§6c): no surface began that one, so its Stop is here.
let turnStop = null, peerTurn = false;
export const chatTurnInFlight = () => turnInFlight;
export const peerTurnInFlight = () => turnInFlight && peerTurn;
export const stopChatTurn = () => { const had = !!turnStop; turnStop?.abort(); return had; };
const turnEnds = new Set();
export const onChatTurnEnd = (fn) => { turnEnds.add(fn); return () => turnEnds.delete(fn); };

// Each failure is reported separately so one bad file doesn't lose the rest. Files past the
// §7 cap are counted, not thrown — `onCapped` fires ONCE per batch.
export const ATTACHMENT_CAP_NOTICE =
  `Up to ${MAX_ATTACHMENTS} images per message — the extra ones were not attached.`;
export const queueAttachments = async (controller, files, onError, onCapped) => {
  let added = 0, capped = 0;
  for (const file of files) {
    if (controller.attachments.length >= MAX_ATTACHMENTS) { capped++; continue; }
    try { await controller.addAttachment(file); added++; }
    catch (err) { onError?.(err, file); }
  }
  if (capped) onCapped?.(capped);
  return added;
};

// Taken before the send consumes the queue, so the user's own message carries its images. A
// video previews its first extracted frame. Display-only — rows never persist images (§12.1).
export const attachmentPreviews = (controller) =>
  (controller?.attachments || [])
    .map((a) => ({
      name: a.name || (a.kind === 'video' ? 'video' : 'image'),
      kind: a.kind || 'image',
      dataUrl: a.dataUrl || a.frames?.[0] || '',
    }))
    .filter((a) => a.dataUrl);

// Only into an EMPTY queue (anything queued since wins), capped, always as analyze-images
// (a video row's preview is the first frame seen).
export const requeueRowAttachments = (controller, attachments = []) => {
  if (!controller || controller.attachments.length) return 0;
  let n = 0;
  for (const at of attachments) {
    if (controller.attachments.length >= MAX_ATTACHMENTS) break;
    if (!at?.dataUrl) continue;
    controller.attachments.push({ name: at.name || 'image', kind: 'image', use: 'analyze', dataUrl: at.dataUrl });
    n++;
  }
  return n;
};

// Only shapes the result ({ ok, kind, text, entry, error }), so the panel and the
// context-menu chat can't drift apart.
export const runChatTurn = async (controller, text, { signal, settings, refuseEdits = '', attachments, card = false } = {}) => {
  try {
    const entry = await controller.send(text, { signal, refuseEdits, attachments, card });
    return { ok: true, text: settledReplyText(entry), entry };
  } catch (err) {
    return { ok: false, error: err, ...describeChatError(err, settings) };
  }
};

// One LOGGED turn, shared by both chat surfaces: the user row plus a pending row, an
// AbortController for Stop, the patch, then cleanup. Never throws; hooks carry the deltas.
// A turn already running refuses this one before it logs a row; begin and cleanup never run.
// `by` names a paired guest's message in a shared chat, `attachments` its pictures (its row shows each `thumb`), and
// no Retry re-runs it as this user's own; `refuseEdits` (else the edit guard's) keeps the plan from running.
export const runLoggedChatTurn = async (controller, text, { settings, begin, onResult, cleanup, by = '', attachments = [], refuseEdits = editGuard(), card = false } = {}) => {
  if (sendElsewhere && !by) return sendElsewhere(text, { onResult, cleanup, controller });
  if (turnInFlight || controller?.busy) {
    const error = chatBusyError();
    const res = { ok: false, error, kind: 'busy', text: error.message };
    onResult?.(res);
    return res;
  }
  turnInFlight = true;
  peerTurn = !!by;
  // The queue is read BEFORE the send drains it, so the images ride the user's own
  // row (they are the user's, not the assistant's).
  appendChatRow({ role: 'user', text, attachments: by ? attachments.map(({ name, thumb, dataUrl }) => ({ name, kind: 'image', dataUrl: thumb || dataUrl })) : attachmentPreviews(controller), ...(by ? { by } : {}), ...(card ? { fromCard: true } : {}) });
  const pending = appendChatRow({ role: 'assistant', text: '…', pending: true });
  const abort = typeof AbortController !== 'undefined' ? new AbortController() : null;
  turnStop = abort;
  begin?.(abort);
  try {
    const res = await runChatTurn(controller, text, { signal: abort?.signal, settings, refuseEdits, attachments, card });
    updateChatRow(pending.id, res.ok
      ? { pending: false, text: res.text, results: res.entry.results, pictures: res.entry.pictures || [], ask: res.entry.ask || null,
        askPreviews: res.entry.askPreviews || [] }
      : { pending: false, text: res.text, error: true, retryText: by ? '' : text, retryCard: card,
        card: res.kind === 'unreachable' || res.kind === 'expired',
        reconnect: res.kind === 'expired' ? (res.serverUrl || '') : null });
    onResult?.(res);
    return res;
  } finally {
    turnInFlight = false;   // cleared BEFORE cleanup: a surface may send again from it
    peerTurn = false;
    turnStop = null;
    for (const fn of [...turnEnds]) fn();
    // Belt and braces: NO row may be left spinning — a forever-pending bubble is the one
    // outcome the user cannot recover from (they cannot even retry).
    if (chatLog().some((r) => r.id === pending.id && r.pending)) {
      updateChatRow(pending.id, { pending: false, error: true, retryText: by ? '' : text, retryCard: card,
        text: 'Error: the turn ended without an answer.' });
    }
    cleanup?.();
  }
};
