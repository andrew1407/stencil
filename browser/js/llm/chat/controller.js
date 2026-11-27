// ── Chat controller: history, attachments, and the send loop ────────────────
// Owns the client-side conversation state (contract §7): history is replayed in full on
// every call (bounded to 32 messages), images follow the replay rule, and attachments are
// downscaled before base64-encoding. Every DOM capability is INJECTED for `node --test`.
import { isVideoFile } from '../../core/export/videoFrame.js';
import { loadSavedServers } from '../../net/connectionStore.js';
import { HISTORY_LIMIT, MAX_ATTACHMENTS, MAX_IMAGE_EDGE, VIDEO_FRAME_COUNT, contourDataUrl,
  downscaleImageToDataUrl, splitDataUrl, thumbnailDataUrl } from './turn.js';
import { createResponder } from './respond.js';
export { CHAT_ATTACHMENTS_EVENT, EDGE_MAP_SENTENCE, HISTORY_LIMIT, MAX_ATTACHMENTS, MAX_IMAGE_EDGE,
  VIDEO_FRAME_COUNT, contourDataUrl, downscaleImageToDataUrl, planEditsTheImage,
  planLoadsWithoutTracing, replayMessages, splitDataUrl } from './turn.js';

// One turn at a time per conversation: a second send while one runs is refused, never queued.
export const CHAT_BUSY_MESSAGE = 'The assistant is already answering — wait for the current turn';
export const chatBusyError = () => Object.assign(new Error(CHAT_BUSY_MESSAGE), { busy: true });
// What the model reads before a paired guest's words (§6c): never the host's answer to a card it holds open.
export const GUEST_TURN_MARK = '[A paired guest\'s message, not the host\'s: a new request, never an answer to a question asked of the host] ';
// A paired guest's pictures (§6c), `{ name, dataUrl }` already downscaled for the model (llm/chat/pairTurns.js), as
// its own turn's attachments. `send`'s `attachments` carry them; the host's staged ones stay staged.
const peerImages = (theirs) => theirs.slice(0, MAX_ATTACHMENTS).map((at) => splitDataUrl(at.dataUrl)).filter(Boolean);

// getClient is re-read per send so settings changes take effect; savedServers is the §10 `connect` pool.
export const createChatController = ({
  stencil,
  getClient,
  exportImage,
  prepareAttachment = downscaleImageToDataUrl,
  extractFrames,
  frameAt,
  loadImage = async (dataUrl, name) => { await stencil.load(dataUrl, { name }); },
  savedServers = loadSavedServers,
  previewThumb = thumbnailDataUrl,
  openIncognito,
  workingSnapshot,
  edgeMap = contourDataUrl,
  onAttachmentsChanged,   // fired when send drains the queued attachments (chip repaint)
  saveProject,            // §2.1 `save` op: async (name) => persist the working image + layout
  copyRendered,           // §10 `copy` op: () => promise of the clipboard write's real outcome
  copyLayoutRendered,     // §10 copy what:"layout": () => promise of the layout-JSON write's outcome
  removeProjectNamed,     // §10 removeProject: async (name) => note-string | null (confirms in-app)
  clearWorkingImage,      // §10 removeProject current:true with nothing saved: async () =>
                          // note-string | null — the `clear` flow behind the same confirm
  clearLocalProjects,     // §10 clearProjects: async () => note-string | null (confirms in-app)
  renameActiveProject,    // §10 renameProject: async (name) => note-string | null (store errors as notes)
  setBlankColor,          // §10 blankColor: async (color) => note-string | null (non-blank → note)
  openProjectNamed,       // §10 openProject: async (name) => note-string | null (confirms in-app)
  copyActiveProject,      // §10 copyProject: async ({what, open, incognito, local}) => note-string | null
  setChatPlacement,       // §10 chat: async ({open, dock}) => note-string | null (the panel's own buttons)
  openDialog,             // §10 dialog: async (name|null) => note-string | null (null closes; executor-deferred)
  clearChatConversation,  // §10 clearChat: async () => note-string | null (confirms in-app; executor-deferred)
  setVoiceChat,           // §10 voiceChat: (on) => note-string | null (browser-only; unsupported → note)
  editorHistory,          // { mark, rewind } over the undo stack: a variant or preview leaves no step
} = {}) => {
  const history = [];       // [{ role, text, images? }] — canonical wire shape
  const attachments = [];   // pending for the next send: { name, kind, use, dataUrl?, frames?, file? }
  // Shared by the send loop and the model round: this turn's images (kept past the queue drain so
  // an EDITING plan can adopt one), the video binding, and a text-only provider's latch.
  const state = { turnAttachments: [], videoInput: null, textOnlyModel: false };
  let inFlight = false;

  // Deliberately NOT the injected previewThumb — that one is the ask-card thumbnailer, and
  // swapping it must not change what the model sees.
  const snapshot = workingSnapshot
    || (exportImage ? async () => thumbnailDataUrl(await exportImage(), MAX_IMAGE_EDGE) : null);

  // The §7 edge map: the snapshot contour-filtered, so its coordinates line up; best-effort.
  const edgeOf = async (snapshotUrl) => {
    try { return splitDataUrl(await edgeMap(snapshotUrl)); } catch { return null; }
  };

  const pushHistory = (msg) => {
    // Of the prior turns replayMessages only ever sends the single most recent image, so keep
    // exactly that one and drop the rest; the wire output stays identical.
    if (msg.images && msg.images.length) {
      let keptPrior = false;
      for (let i = history.length - 1; i >= 0; i--) {
        const m = history[i];
        if (!(m.images && m.images.length)) continue;
        if (!keptPrior) { m.images = [m.images[m.images.length - 1]]; keptPrior = true; }
        else delete m.images;
      }
    }
    history.push(msg);
    if (history.length > HISTORY_LIMIT) history.splice(0, history.length - HISTORY_LIMIT);
  };

  const respond = createResponder({
    stencil, state, history, pushHistory, edgeOf, snapshot, getClient, loadImage, frameAt,
    exportImage, previewThumb, savedServers, openIncognito, editorHistory,
    caps: { saveProject, copyRendered, copyLayoutRendered, removeProjectNamed, clearWorkingImage,
      clearLocalProjects, renameActiveProject, setBlankColor, openProjectNamed, copyActiveProject, setChatPlacement,
      openDialog, clearChatConversation, setVoiceChat },
  });

  const controller = {
    history,
    attachments,
    get videoInput() { return state.videoInput; },
    get busy() { return inFlight; },

    // Images are downscaled now; a video's bytes never go to the LLM, only its sampled frames.
    async addAttachment(file) {
      if (attachments.length >= MAX_ATTACHMENTS) {
        throw new Error(`up to ${MAX_ATTACHMENTS} images per message`);
      }
      const type = (file && file.type) || '';
      if (isVideoFile(file)) {
        if (!extractFrames) throw new Error('Video attachments are not supported here');
        const frames = await extractFrames(file, VIDEO_FRAME_COUNT);
        attachments.push({ name: file.name || 'video', kind: 'video', use: 'analyze', frames, file });
      } else if (type.startsWith('image/')) {
        const dataUrl = await prepareAttachment(file);
        attachments.push({ name: file.name || 'image', kind: 'image', use: 'analyze', dataUrl });
      } else {
        throw new Error(`Not an image or video (got "${type || 'unknown'}")`);
      }
      return attachments[attachments.length - 1];
    },
    // An already-encoded base64 data: URL for the next send (stencil.prompt({ images })).
    addImageDataUrl(dataUrl, name = 'image') {
      if (attachments.length >= MAX_ATTACHMENTS) {
        throw new Error(`up to ${MAX_ATTACHMENTS} images per message`);
      }
      if (!splitDataUrl(dataUrl)) throw new Error('images must be base64 data: URLs');
      attachments.push({ name, kind: 'image', use: 'analyze', dataUrl });
      return attachments[attachments.length - 1];
    },
    removeAttachment(i) { attachments.splice(i, 1); },
    // A fresh conversation: settings and the working image stay.
    clearConversation() {
      history.length = 0;
      attachments.length = 0;
      state.videoInput = null;
      // A fresh conversation re-tries the working-image attachment: the user may well
      // have switched to a vision model between the two.
      state.textOnlyModel = false;
    },
    // A RESTORED conversation (§12): text-only turns in display form; attachments are per-session.
    seedHistory(messages) {
      history.length = 0;
      attachments.length = 0;
      state.videoInput = null;
      for (const m of messages || []) {
        if ((m?.role === 'user' || m?.role === 'assistant') && typeof m?.text === 'string' && m.text) {
          history.push({ role: m.role, text: m.text });
        }
      }
      if (history.length > HISTORY_LIMIT) history.splice(0, history.length - HISTORY_LIMIT);
    },
    setAttachmentUse(i, use) { if (attachments[i]) attachments[i].use = use; },
    // Retry: the drained analyze-attachments, only into an empty queue; the video stays bound.
    requeueLastTurnAttachments() {
      if (attachments.length) return;
      for (const at of state.turnAttachments) {
        if (attachments.length >= MAX_ATTACHMENTS) break;
        attachments.push({ name: at.name, kind: 'image', use: 'analyze', dataUrl: at.dataUrl });
      }
    },

    // Typed LlmErrors and invalid-plan errors propagate as chat errors, never parsed as plans.
    async send(text, { signal, refuseEdits = '', attachments: theirs = [] } = {}) {
      if (inFlight) throw chatBusyError();
      inFlight = true;
      try { return await turn(text, signal, refuseEdits, theirs); } finally { inFlight = false; }
    },
  };

  const turn = async (text, signal, refuseEdits, theirs) => {
    const client = getClient();

    const images = [];
    // The working image rides along automatically, ahead of the user's own attachments.
    const preWarnings = [];
    // The §7 edge map of this turn's snapshot. Wire-only: it rides the request
    // directly after the snapshot but never enters history (see respond).
    let edgeImage = null;
    if (snapshot && !state.textOnlyModel && stencil?.imageSize && (!refuseEdits?.peer || refuseEdits.shown?.())) {
      try {
        const url = await snapshot();
        const img = splitDataUrl(url);
        if (img) {
          images.push(img);
          edgeImage = await edgeOf(url);
        }
      } catch {
        // An empty editor sends no snapshot; the turn is still a valid text conversation.
      }
    }
    const autoAttached = images.length > 0;
    const peer = !!refuseEdits?.peer;   // a paired guest's message (§6c): it sees the picture of a shared project alone
    // THIS turn's attachments, kept past the queue drain and across turns that queue nothing new:
    // an ask-card answer arrives attachment-less, and its editing plan must still adopt the image.
    if (attachments.length && !peer) state.turnAttachments = [];

    // 'working' images load into the editor; every image and sampled frame attaches to this turn.
    for (const at of peer ? [] : attachments) {
      if (at.kind === 'image') {
        if (at.use === 'working') await loadImage(at.dataUrl, at.name);
        else state.turnAttachments.push({ dataUrl: at.dataUrl, name: at.name });
        const img = splitDataUrl(at.dataUrl);
        if (img) images.push(img);
      } else {
        if (at.use === 'working') state.videoInput = at;
        for (const f of at.frames || []) {
          const img = splitDataUrl(f);
          if (img) images.push(img);
        }
      }
    }
    if (!peer) { attachments.length = 0; onAttachmentsChanged?.(); } else images.push(...peerImages(theirs));

    const userMsg = { role: 'user', text: `${peer ? GUEST_TURN_MARK : ''}${String(text ?? '')}`, ...(peer ? { peer } : {}) };
    if (images.length) userMsg.images = images;
    pushHistory(userMsg);
    return respond({ signal, preWarnings, autoAttached, continued: false, edgeImage, deferred: [], refuseEdits });
  };

  return controller;
};
