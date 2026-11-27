// The host answering its guests' messages in a shared chat (contracts/pair/pair-contract.md §6c): one at a time
// after any turn already running, each judged as its answer lands, stopped when sharing stops, the pairing ends
// or its guest goes. Desktop twin: desktop/src/app/chat/ChatShare.cpp.
import PAIR from '../../../../common/config/pair.json' with { type: 'json' };
import { chatTurnInFlight, onChatTurnEnd, runLoggedChatTurn, sharedChatController } from './session.js';
import { loadLlmSettings } from '../settings.js';
import { cutChars } from '../../net/pair/deviceName.js';
import { peerAttachments } from './pairPictures.js';

// What a guest's turn says instead of changing anything: a viewer's, a plan beyond `chat.guestOps`, the editor on a
// project the host does not share, and a guest gone before its answer landed.
export const viewerGuestNote = (name) => `${name || 'This guest'} joined as a viewer, so nothing was changed — make them an editor in the Pairing window to let their requests edit.`;
export const guestOpsNote = (name) => `${name || 'A guest'}'s message can only edit the shared picture, so nothing was changed.`;
export const unsharedNote = (name) => `The editor shows a project that is not shared, so ${name || 'the guest'}'s message changed nothing.`;
export const goneNote = (name) => `${name || 'The guest'} left the pairing, so nothing was changed.`;

// A guest named as the host is told apart wherever the shared chat shows it: `by` carries a name, no more.
const GUEST_MARK = ' (guest)';
const fold = (s) => String(s ?? '').normalize('NFKC').trim().toLowerCase();
export const guestBy = (name, hostName) => {
  const by = name || 'Guest';
  return fold(by) === fold(hostName) ? `${cutChars(by, PAIR.caps.maxNameChars - GUEST_MARK.length)}${GUEST_MARK}` : by;
};

const turnEnded = () => new Promise((resolve) => { const off = onChatTurnEnd(() => { off(); resolve(); }); });

// Whether the editor shows a project the host shares: only then does a guest's turn see its picture (§6c).
const sharedShown = (app, ctl) => () => ctl.state.shared.map(String).includes(String(app.activeProjectId));
// What a guest's turn may do as its answer lands: its access then, and edits only on a shared project.
const judgeOf = (app, ctl, guest) => () => {
  const { peers, shared } = ctl.state;
  const now = peers.find((p) => p.id === guest.id);
  if (!now) return { ops: [], note: goneNote(guest.name) };
  if (now.access === 'view') return { ops: [], note: viewerGuestNote(now.name) };
  if (!sharedShown(app, ctl)()) return { ops: [], note: unsharedNote(now.name) };
  return { ops: PAIR.chat.guestOps, note: guestOpsNote(now.name) };
};

// `sharing()` is whether the host shares now; `prepare` turns a message's posted pictures into its attachments.
export const guestTurns = (app, ctl, sharing, { prepare = peerAttachments } = {}) => {
  const queue = [];   // guests' messages still to answer; the host caps how many wait (caps.maxChatPending)
  let draining = false, round = 0, running = null;   // a round per sharing: nothing waits into the next
  const present = (guest) => ctl.state.peers.some((p) => p.id === guest.id);
  const answer = async ({ guest, text, images }, at) => {
    if (!present(guest)) return;   // removed or gone while it waited: not answered
    const attachments = await prepare(images || []);
    while (chatTurnInFlight()) await turnEnded();
    if (at !== round || !sharing() || !present(guest)) return;
    await runLoggedChatTurn(sharedChatController(app), text, {
      settings: loadLlmSettings(), by: guestBy(guest.name, ctl.displayName?.() || ''), attachments,
      refuseEdits: { peer: true, judge: judgeOf(app, ctl, guest), shown: sharedShown(app, ctl) },
      begin: (abort) => { running = { guest, abort }; }, cleanup: () => { running = null; },
    });
  };
  const drain = async () => {
    if (draining) return;
    draining = true;
    try {
      while (queue.length && sharing()) {
        if (chatTurnInFlight()) { await turnEnded(); continue; }
        const post = queue.shift();
        try { await answer(post, round); } finally { post.done?.(); }
      }
    } finally { draining = false; }
  };
  return {
    take(post) { queue.push(post); drain(); },
    // Sharing stopped or the pairing ended: what waited is never answered, and the turn running stops.
    drop() { round += 1; for (const q of queue.splice(0)) q.done?.(); running?.abort?.abort(); },
    // A guest that left or was removed: its turn stops.
    peersChanged() { if (running && !present(running.guest)) running.abort?.abort(); },
  };
};
