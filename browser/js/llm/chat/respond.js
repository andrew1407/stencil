// The model round behind a chat turn (llm-contract.md §7): the wire copy's edge map, the
// text-only retry, plan execution, the auto-continuation, and the §10 deferred flush at the end.
import { EDITOR_SYSTEM_PROMPT, parseOpPlan, executeOpPlan, renderAskPreviews } from '../plan/opPlan.js';
import { CONTINUATION_NOTE } from './store.js';
import { typedByUser } from '../plan/userEcho.js';
import { EDGE_MAP_SENTENCE, attachmentSaveName, isImageRejection, planEditsTheImage,
  planLoadsWithoutTracing, replayMessages, splitDataUrl, whilePlanRuns } from './turn.js';

// A turn that may change nothing (contracts/pair §6b/§6c): `refuseEdits` is a note refusing every editing plan,
// `{ note, ops }` refusing one naming an op outside `ops`, or a guest's `{ peer, judge }`, judged as its answer lands.
const judged = (r) => (r?.judge ? { peer: true, ...r.judge() } : r);
const editsAnything = (plan) => !!(plan.actions?.length || plan.variants?.length);
const refusalOf = (plan, r) => {
  if (!r || !editsAnything(plan)) return '';
  if (typeof r === 'string') return r;
  if (r.peer && plan.variants?.length) return r.note;   // variants write result files beside the host's picture
  const named = [...(plan.actions || []), ...(plan.variants || []).flatMap((v) => v.actions || [])];
  return named.every((a) => r.ops.includes(a.op)) ? '' : r.note;
};
// The refused turn, its reason replayed to the model in place of the plan; null when the plan may run (a
// guest's then raising no card).
const refuse = (plan, raw, history, preWarnings) => {
  const r = judged(raw);
  const why = refusalOf(plan, r);
  if (!why && r?.peer && plan.ask) { plan.ask = null; preWarnings.push(GUEST_ASK_NOTE); }
  const said = history[history.length - 1];
  plainOf.set(said, wordsOf(plan.reply));
  if (!why) return null;
  said.text = refusedRaw(plan, why);
  plainOf.set(said, said.text);
  return refusedTurn(plan, preWarnings, why);
};
const refusedTurn = (plan, preWarnings, why) => ({ reply: plan.reply, warnings: preWarnings.concat(plan.warnings, [why]),
  results: [], ask: null, askPreviews: [], chatOnly: false });
// The reply's text; its §6.6 pictures go to the turn's `shown`, never to history (llm-chat §14.4). A client
// without chatReply answers text alone.
const replyText = async (client, turn, shown) => {
  if (!client.chatReply) return client.chat(turn);
  const { text, images = [], dropped = 0 } = await client.chatReply(turn);
  if (shown) { shown.images.push(...images); shown.dropped += dropped; }
  return text;
};
// §11 on a paired guest's turn: a question the host's assistant asks there is the host's alone to answer.
export const GUEST_ASK_NOTE = 'The assistant asked a question only the host can answer, so no choice was offered.';
// An answer's words as a plan that does nothing. A refused turn replays its words and why, none of its plan — else the
// model's next answer builds on edits never made.
const wordsOf = (reply) => JSON.stringify({ version: 1, reply, actions: [], variants: [] });
const refusedRaw = (plan, why) => wordsOf(`[Not applied: ${why}] My reply, none of it done: ${plan.reply}`);
// What a paired guest's turn replays (§6c): each earlier answer's words, never its plan, which names the host's
// servers, projects, files and URLs, and no earlier picture. `plainOf`: a history answer → its words alone.
const plainOf = new WeakMap();
const replayFor = (history, refuseEdits) => {
  const msgs = replayMessages(history);
  if (!refuseEdits?.peer) return msgs;
  const from = history.slice(-msgs.length);
  return msgs.map((m, i) => (i === msgs.length - 1 ? m : { role: m.role, text: plainOf.get(from[i]) ?? m.text }));
};
// An EDITING plan adopts the just-attached picture only when the editor is EMPTY; with an image already open the
// attachment stays a reference (§7).
const adoptAttachment = async (plan, { autoAttached, attached, loadImage, preWarnings }) => {
  if (autoAttached || !attached.length || !planEditsTheImage(plan)) return;
  const adopt = attached[0];
  try {
    await loadImage(adopt.dataUrl, adopt.name);
    preWarnings.push(`opened ${adopt.name} in the editor first — the actions ran on it`);
  } catch { /* loading failed: the ops report their own trouble */ }
};

// `state` is the controller's own mutable turn state (attachments, video binding, the text-only
// latch); `caps` is the §10 capability bag every op execution replays.
export const createResponder = ({ stencil, state, history, pushHistory, edgeOf, snapshot,
  getClient, loadImage, frameAt, exportImage, previewThumb, savedServers, openIncognito, editorHistory, caps }) => {
  const { clearChatConversation, openDialog, saveProject } = caps;

  // The §4 prompt + §10 settings block plus a short dynamic suffix (§4 allows appending). The
  // §7 edge-map sentence rides the suffix only when this turn attached the edge map.
  const buildSystem = (withEdgeMap = false, peer = false) => {
    let s = EDITOR_SYSTEM_PROMPT;
    const size = stencil?.imageSize;
    if (size) s += `\n\nCurrent working image: ${size.width}x${size.height} px.`;
    // A paired guest's turn is told no file name of the host's (contracts/pair §6c).
    if (state.videoInput) s += `\nThe current input is a video${peer ? '' : ` (${state.videoInput.name})`} — "frame" ops are valid.`;
    if (withEdgeMap) s += `\n${EDGE_MAP_SENTENCE}`;
    return s;
  };

  // §10 clearChat and `dialog` land at the turn's true END — after the §7 continuation round and
  // the §3 passes. Both rounds feed one `deferred` list, deduped by op.
  const flushDeferred = async (deferred, warnings) => {
    if (!deferred.length) return;
    // One action per deferred op, and it is the LAST one asked for: a plan that closes one window
    // and opens another ends with the second one open.
    const byOp = new Map();
    for (const a of deferred) byOp.set(a.op, a);
    const actions = [...byOp.values()];
    // Every DEFERRED op's capability rides along — a replay missing one would fail the
    // op at the very end of a turn that had otherwise gone through.
    const { warnings: w } = await executeOpPlan({ actions, variants: [], warnings: [] }, stencil,
      { clearChatConversation, openDialog });
    warnings.push(...w);
  };

  // One model round on the current history, split out so a §7 auto-continuation can run a second; `refuseEdits` above.
  const respond = async ({ signal, preWarnings, autoAttached, continued, edgeImage = null, deferred = [], refuseEdits = '' }) => {
    const client = getClient();
    const peer = !!refuseEdits?.peer;
    const messages = replayFor(history, refuseEdits);
    // §7 edge map: spliced into the WIRE copy only, directly after the working snapshot (images[0]).
    // History never holds it, so the replay rule keeps picking a real snapshot/attachment.
    const withEdgeMap = !!edgeImage && !state.textOnlyModel;
    if (withEdgeMap) {
      const last = messages[messages.length - 1];
      last.images = [last.images[0], edgeImage, ...last.images.slice(1)];
    }

    let raw;
    try {
      raw = await replyText(client, { system: buildSystem(withEdgeMap, peer), messages, signal }, state.shown);
    } catch (err) {
      // A text-only model rejects the auto-attached snapshot: stop attaching it for the session,
      // strip the images out of the replayed history, and retry ONCE.
      if (!autoAttached || !isImageRejection(err)) throw err;
      state.textOnlyModel = true;
      for (const m of history) delete m.images;
      preWarnings.push('this model is text-only, so the picture was not sent — pick a vision model to ask about the image itself');
      raw = await replyText(client, { system: buildSystem(false, peer), messages: replayFor(history, refuseEdits), signal }, state.shown);
    }
    // Replay the RAW model text as the assistant turn so the model keeps answering
    // in pure-JSON form; the parsed `reply` is what the user sees.
    pushHistory({ role: 'assistant', text: raw });
    plainOf.set(history[history.length - 1], wordsOf(''));   // a plan that fails to parse names nothing to a guest

    const plan = parseOpPlan(raw);
    if (plan.chatOnly && /^\s*[{`]/.test(raw) && /"(op|actions|version)"/.test(raw)) {
      plan.warnings.push('That answer looks like a plan, but its JSON is malformed — nothing was executed. Retry, or switch to a larger model.');
    } else if (plan.chatOnly && /^\s*</.test(raw) && /<\w+[\s>]/.test(raw)) {
      plan.warnings.push('The model answered with markup instead of a Stencil plan — nothing was executed. Retry, or switch to a larger model.');
    }
    const refused = refuse(plan, refuseEdits, history, preWarnings); if (refused) return refused;
    const attached = peer ? [] : state.turnAttachments;   // a paired guest's turn adopts none of this user's (§6c)
    await adoptAttachment(plan, { autoAttached, attached, loadImage, preWarnings });
    const loadFrame = (state.videoInput && frameAt)
      ? async (idx) => { await loadImage(await frameAt(state.videoInput.file, idx), `frame${idx}`); }
      : null;
    // §10 openUrl guard: the pool of URLs the model may echo — what the user TYPED in this session
    // (the assistant's text, a paired guest's and a turn restored from a saved chat never count).
    const userText = () => history.filter(typedByUser).map((m) => m.text).join('\n');
    // §2.1: the turn's attachments, 1-based, as the `image` op indexes them — the same list the
    // empty-canvas adoption draws from.
    let activeAttachment = attached.length === 1 ? attached[0] : null;
    const loadAttachment = async (index) => {
      const at = attached[index - 1];
      if (!at) throw new Error(`this message attached ${attached.length} image(s)`);
      await loadImage(at.dataUrl, at.name);
      activeAttachment = at;
    };
    const { results, warnings } = await whilePlanRuns(() => executeOpPlan(plan, stencil, {
      ...caps, exportImage, loadFrame, savedServers, userText, openIncognito, loadAttachment, editorHistory,
      deferredSink: deferred,
      saveProject: saveProject
        ? (name) => saveProject(name || attachmentSaveName(activeAttachment))
        : null,
    }), signal);
    if (!continued && planLoadsWithoutTracing(plan) && snapshot && !state.textOnlyModel && stencil?.imageSize) {
      // Wire-only (§7): the persistence layer owns this string and refuses to store
      // it, so a restored transcript can never show the machinery (§12.1).
      const note = { role: 'user', text: CONTINUATION_NOTE };
      let nextEdge = null;
      try {
        const url = await snapshot();
        const img = splitDataUrl(url);
        if (img) {
          note.images = [img];
          nextEdge = await edgeOf(url);   // fresh edge map for the fresh image, wire-only
        }
      } catch { /* no snapshot → the note alone still moves the turn along */ }
      if (note.images) {
        pushHistory(note);
        const next = await respond({ signal, preWarnings, autoAttached: true, continued: true, edgeImage: nextEdge, deferred, refuseEdits });
        // The continuation round finished — NOW the turn is over: run what both
        // rounds deferred, folding its notes into the merged warnings.
        const combined = warnings.concat(next.warnings);
        await flushDeferred(deferred, combined);
        return { ...next, warnings: combined, results: results.concat(next.results) };
      }
    }
    // §3.0: the turn ends HERE — no post-plan model round follows the reply. §11 option previews
    // render AFTER the edits ran, and against a copy, so the question leaves the image untouched.
    const { previews, warnings: askWarnings } =
      await renderAskPreviews(plan.ask, stencil, { exportImage, loadFrame, editorHistory });
    // The card shows small thumbs only — never store the full-resolution exports.
    const askPreviews = [];
    for (const p of previews) askPreviews.push({ ...p, dataUrl: await previewThumb(p.dataUrl) });
    // Outermost round only — a continued round hands its deferred actions back
    // to the caller, which flushes them once the whole turn is over.
    if (!continued) await flushDeferred(deferred, warnings);
    return {
      reply: plan.reply, warnings: preWarnings.concat(warnings, askWarnings), results,
      ask: plan.ask, askPreviews, chatOnly: plan.chatOnly,
    };
  };
  return respond;
};
