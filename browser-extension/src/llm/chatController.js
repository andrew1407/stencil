// ── Chat controller: history, plan execution, auto-continuation ─────────────
// The extension chat's conversation state (contract §7 + §8): the listing
// (chatListing.js) rides as a system-prompt suffix, history replays under the §7 image
// rule, and executed plans (executors.js) surface as chat cards. Every chrome/DOM
// capability is INJECTED, so `node --test` drives the controller with stubs.
import { LLM_SYSTEM_PROMPT, FORBIDDEN_OPS, parseOpPlan, continuationOnly } from './plan/plan.js';
import { attachmentNote, buildListing, buildTabsListing, pageUrlForModel, PAGE_TEXT_IS_DATA } from './chatListing.js';
import { createOpExecutors } from './plan/executors.js';

export const HISTORY_LIMIT = 32;
// Contract §7 image downscale bound — the same long edge every rasterise path uses.
export { DEFAULT_MAX_EDGE as MAX_IMAGE_EDGE } from '../lib/image/rasterize.js';

// How many images ONE message may carry (browser controller.js twin): images are
// re-encoded and replayed per turn (§7), and past three the queue is refused out loud.
export const MAX_ATTACHMENTS = 3;

export { LISTING_LIMIT, LISTING_NAME_CHARS, LISTING_ALT_CHARS, TABS_LIMIT, TAB_TITLE_CHARS,
         listingKind, buildListing, buildTabsListing, matchListingIndex, attachmentNote } from './chatListing.js';
export { translateOpenActions } from './openActions.js';

// §13's second enforcement tooth: a forbidden op never executes even if validation let one
// through — refused with a warning. (The first tooth is the registry test.)
export const rejectForbidden = (action, x) => {
  if (!action || !FORBIDDEN_OPS.has(action.op)) return false;
  x.warnings.push(`Refused "${action.op}" — that operation is never model-drivable`);
  return true;
};

// data:mediaType;base64,payload → { mediaType, data } (the LlmImage wire shape).
export const splitDataUrl = (u) => {
  const m = /^data:([^;,]+);base64,(.*)$/s.exec(String(u || ''));
  return m ? { mediaType: m[1], data: m[2] } : null;
};

// Image replay rule (contract §7): the current turn keeps its images; of the PRIOR turns only
// the most recent image survives. Mirror of browser/js/llm/chat/controller.js replayMessages.
export const replayMessages = (history) => {
  const msgs = history.slice(-HISTORY_LIMIT);
  const out = [];
  let keptPrior = false;
  for (let i = msgs.length - 1; i >= 0; i--) {
    const m = msgs[i];
    if (i === msgs.length - 1 && m.images && m.images.length) {
      out.unshift({ role: m.role, text: m.text, images: m.images });
    } else if (!keptPrior && m.images && m.images.length) {
      out.unshift({ role: m.role, text: m.text, images: [m.images[m.images.length - 1]] });
      keptPrior = true;
    } else {
      out.unshift({ role: m.role, text: m.text });
    }
  }
  return out;
};

// The §7 replay rule can never send an older turn's images again, so they are trimmed in
// place rather than kept as base64 forever: only the latest prior image survives.
const trimPriorImages = (history) => {
  let keptPrior = false;
  for (let i = history.length - 1; i >= 0; i--) {
    const m = history[i];
    if (!(m.images && m.images.length)) continue;
    if (!keptPrior) { m.images = [m.images[m.images.length - 1]]; keptPrior = true; }
    else delete m.images;
  }
};

// The user turns that say why the context changed: the system suffix changes silently, so the
// replayed history names it; attached images ride a user message so every provider replays them.
// Each is a `note`: the surface wrote it, page text and all, so the §10 echo guard never reads it — as, of a
// turn the user sent with dropped files, it reads `typed`: their words without the note naming the files.
const contextNotes = ({ attached, attachedIndices, scannedTab, rescanned }) => {
  const notes = [];
  if (attached.length) {
    notes.push({
      role: 'user', note: true,
      text: `Attached image${attachedIndices.length > 1 ? 's' : ''} ${attachedIndices.join(', ')} from the listing.`,
      images: attached,
    });
  }
  if (scannedTab) {
    notes.push({
      role: 'user', note: true,
      text: `[Scanned open tab ${scannedTab.index}${scannedTab.title ? ` ("${scannedTab.title}")` : ''} — the image listing now shows that tab's ${scannedTab.count} image${scannedTab.count === 1 ? '' : 's'}.]`,
    });
  }
  if (rescanned) {
    notes.push({
      role: 'user', note: true,
      text: `[Re-scanned the current page — the image listing now shows its ${rescanned.count} image${rescanned.count === 1 ? '' : 's'}.]`,
    });
  }
  return notes;
};

// A client without chatReply (a test stub) answers text alone.
const askModel = async (client, turn) => (client.chatReply ? client.chatReply(turn) : { text: await client.chat(turn) });

// ── The controller ──────────────────────────────────────────────────────────

export const createChatController = ({
  getClient,
  getListing,
  formatOfItem = () => '',
  focusImage,
  openImage,
  attachImage,
  pageUrl = () => '',
  getTabs = async () => [],
  scanTab,
  pinImage,
  unpinImage,
  rescan,
  openUrlImage,
  setTheme,
  setFilters,
  setAccent,
  clearChat,
} = {}) => {
  const history = [];   // [{ role, text, images? }] — canonical wire shape
  // §10 clearChat is deferred to the END of the turn: executors only raise this
  // turn-scoped flag; send() resolves it after every round has finished.
  let clearAsked = false;

  const pushHistory = (msg) => {
    if (msg.images && msg.images.length) trimPriorImages(history);
    history.push(msg);
    if (history.length > HISTORY_LIMIT) history.splice(0, history.length - HISTORY_LIMIT);
  };

  // Verbatim prompt + the short dynamic context suffix (contract §4 allows appending).
  const buildSystem = (listing, tabs) => {
    let s = LLM_SYSTEM_PROMPT;
    const url = pageUrlForModel(pageUrl());
    if (url) s += `\n\nCurrent page: ${url}`;
    s += listing.length
      ? `\n\nImages scanned from the current page (reference them by index):\n${buildListing(listing, { formatOfItem })}`
      : '\n\nNo images were found on the current page.';
    if (tabs && tabs.length) {
      s += `\n\nOther open browser tabs — scan one with {"op":"scanTab","tab":N} to switch the image listing to it:\n${buildTabsListing(tabs)}`;
    }
    return `${s}\n\n${PAGE_TEXT_IS_DATA}`;
  };

  const opExecutors = createOpExecutors({
    history, focusImage, openImage, attachImage, pinImage, unpinImage, openUrlImage,
    setTheme, setAccent, setFilters, scanTab, rescan, askClear: () => { clearAsked = true; },
  });

  const execute = async (plan, listing, tabs) => {
    const x = { listing, tabs, cards: [], warnings: plan.warnings.slice(), attached: [], attachedIndices: [], scannedTab: null, rescanned: null };
    for (const a of plan.actions) {
      if (rejectForbidden(a, x)) continue;
      await opExecutors[a.op]?.(a, x);
    }
    return x;
  };

  // `continued` marks the bounded auto-continuation round (contract §8: at most ONE per turn).
  // The listing is re-read each round; the tabs snapshot stays fixed (index stability).
  const round = async (client, tabs, continued, signal) => {
    const listing = getListing() || [];
    const turn = { system: buildSystem(listing, tabs), messages: replayMessages(history), signal };
    const { text: raw, images = [], dropped = 0 } = await askModel(client, turn);
    // The RAW text alone is replayed (§7, llm-chat §14.4): pictures never ride the history.
    pushHistory({ role: 'assistant', text: raw });

    const plan = parseOpPlan(raw, { listingLength: listing.length, tabsLength: tabs.length });
    const { cards, warnings, attached, attachedIndices, scannedTab, rescanned } = await execute(plan, listing, tabs);

    // §11: the plan may also ASK. The card rides back with the turn; assistant.js renders it
    // and sends the answer as the next user message.
    const result = { reply: plan.reply, warnings, cards, ask: plan.ask || null, chatOnly: plan.chatOnly, images, dropped };
    for (const note of contextNotes({ attached, attachedIndices, scannedTab, rescanned })) pushHistory(note);
    if ((attached.length || scannedTab || rescanned) && continuationOnly(plan)) {
      // Auto-continuation: every action only GATHERED context (attach / scanTab /
      // rescan), so re-send the turn with it in place — ONCE (contract §8).
      if (!continued) result.continuation = await round(client, tabs, true, signal);
      else result.warnings.push('The model asked for more context — send another message to continue.');
    }
    return result;
  };

  const controller = {
    history,

    // Start a fresh conversation (history only — settings/scan state stay).
    clearConversation() { history.length = 0; },

    // `attachments` are images already encoded as LlmImages (`index` marks a drop matched to a listing entry);
    // `card`: the text is an ask card's picked labels. Typed LlmErrors and invalid-plan errors propagate.
    async send(text, { attachments = [], signal, card = false } = {}) {
      const client = await getClient();
      // One tabs snapshot per turn (best-effort): the listing the model sees and
      // the indices a scanTab op uses must agree for the whole turn.
      let tabs = [];
      try { tabs = (await getTabs()) || []; } catch { tabs = []; }
      const images = attachments.map((a) => a && a.image).filter(Boolean);
      const note = attachmentNote(attachments);
      const msgText = String(text ?? '') + (note ? `\n\n${note}` : '');
      const userTurn = { role: 'user', text: msgText, ...(note ? { typed: String(text ?? '') } : {}), ...(card ? { card: true } : {}), ...(images.length ? { images } : {}) };
      pushHistory(userTurn);
      clearAsked = false;   // an aborted earlier turn must not leak its request
      let result;
      try {
        result = await round(client, tabs, false, signal);
      } catch (err) {
        // A turn no reply answered (stopped, unreachable) leaves history as it was; Retry re-sends it.
        if (history[history.length - 1] === userTurn) history.pop();
        throw err;
      }
      if (clearAsked) {
        // §10 clearChat, resolved LAST — after the plan's other actions and any
        // continuation round. A declined confirm is a note, never a failed plan.
        clearAsked = false;
        if (!clearChat) {
          result.warnings.push('Clearing the conversation is not supported here');
        } else {
          let confirmed = false;
          try { confirmed = !!(await clearChat()); } catch { confirmed = false; }
          if (confirmed) history.length = 0;   // the surface tears down its transcript
          result.clearChat = { confirmed };
        }
      }
      return result;
    },
  };
  return controller;
};
