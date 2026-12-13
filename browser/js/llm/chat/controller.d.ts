// Chat controller: history, attachments, and the send loop. Owns the client-side
// conversation state (contract §7): history is replayed in full on every call (bounded to
// HISTORY_LIMIT), images follow the replay rule, attachments are downscaled before
// base64-encoding. Every DOM capability is INJECTED for `node --test`.
import type { Stencil } from '../../console/stencilApi.js';
import type { ChatMessage, LlmClient } from '../client.js';
import type { AskPreview, PlanAsk, SavedServerEntry, VariantResult } from '../plan/opPlan.js';
import type { EditorHistory } from '../plan/sandbox.js';
import type { CopyProjectRequest } from '../../core/project/copy/options.js';
import type { ReplyPicture } from '../generatedPictures.js';
export { CHAT_ATTACHMENTS_EVENT, EDGE_MAP_SENTENCE, HISTORY_LIMIT, MAX_ATTACHMENTS, MAX_IMAGE_EDGE,
  VIDEO_FRAME_COUNT, contourDataUrl, downscaleImageToDataUrl, planEditsTheImage,
  planLoadsWithoutTracing, replayMessages, splitDataUrl } from './turn.js';

/** What a turn may change: the ops it may run, and what is said when its plan names another. */
export interface TurnRefusal { note: string; ops: readonly string[]; }
/** A paired guest's turn in a shared chat (contracts/pair §6c), judged as its answer lands; `shown()`: the editor shows
 *  a project the host shares, the one picture of the host's the turn may see. */
export interface PeerTurn { peer: true; judge: () => TurnRefusal; shown?: () => boolean; }
/** A paired guest's picture (contracts/pair §6c): the model's downscaled copy, and the thumbnail its row shows. */
export interface PeerAttachment { name: string; dataUrl: string; thumb?: string; }
/** A queued attachment. Videos are sampled into `frames`; the bytes never reach the model. */
export interface Attachment {
  name: string;
  kind: 'image' | 'video';
  /** 'working' loads it into the editor on send; 'analyze' only attaches it to the turn. */
  use: 'analyze' | 'working';
  dataUrl?: string;
  frames?: string[];
  file?: File;
}

/** What one turn produced. Typed LlmErrors and invalid-plan errors propagate instead. */
export interface TurnResult {
  reply: string;
  warnings: string[];
  results: VariantResult[];
  ask: PlanAsk | null;
  /** The §11 option previews, thumbnail-sized. */
  askPreviews: AskPreview[];
  chatOnly: boolean;
  /** The reply's decoded §6.6 pictures (llm-chat §14): shown, never persisted or replayed. */
  pictures?: ReplyPicture[];
  /** The one dropped-pictures line (llm-chat §14), absent when none was dropped. */
  pictureNote?: string;
}

/** A note string when nothing happened (unknown / ambiguous / declined), null when the work was done. */
export type CapabilityNote = string | null;

/** The §10 / §2.1 capabilities the surface injects (llm/adapters/*); an absent one makes its op note+skip or fail. */
export interface ChatCapabilities {
  exportImage?: () => Promise<string>;
  /** The pool §10 `connect` resolves in — the user's saved servers, never a model-named host. */
  savedServers?: () => SavedServerEntry[];
  openIncognito?: (url: string) => Promise<void>;
  saveProject?: (name?: string | null) => Promise<string>;
  copyRendered?: () => Promise<unknown>;
  copyLayoutRendered?: () => Promise<unknown>;
  removeProjectNamed?: (name: string) => Promise<CapabilityNote>;
  clearWorkingImage?: () => Promise<CapabilityNote>;
  clearLocalProjects?: (keepCurrent: boolean) => Promise<CapabilityNote>;
  renameActiveProject?: (name: string) => Promise<CapabilityNote>;
  setBlankColor?: (color: string) => Promise<CapabilityNote>;
  openProjectNamed?: (name: string, last: boolean) => Promise<CapabilityNote>;
  copyActiveProject?: (req: CopyProjectRequest) => Promise<CapabilityNote>;
  clearChatConversation?: () => Promise<CapabilityNote>;
  setChatPlacement?: (placement: { open?: boolean | null; dock?: string | null }) => Promise<CapabilityNote>;
  /** null closes whatever dialog is open. */
  openDialog?: (name: string | null) => Promise<CapabilityNote>;
  setVoiceChat?: (on: boolean) => CapabilityNote;
  /** Marks and rewinds the undo stack, so a variant or preview leaves no step behind. */
  editorHistory?: EditorHistory;
}

export interface ChatControllerOptions extends ChatCapabilities {
  stencil?: Stencil;
  /** Re-read per send, so settings changes take effect. */
  getClient: () => LlmClient;
  prepareAttachment?: (file: Blob) => Promise<string>;
  extractFrames?: (file: File, count: number) => Promise<string[]>;
  frameAt?: (file: File, index: number) => Promise<string>;
  loadImage?: (dataUrl: string, name?: string) => Promise<void>;
  previewThumb?: (dataUrl: string) => Promise<string>;
  /** The §7 auto-attach; defaults to exportImage downscaled to MAX_IMAGE_EDGE. */
  workingSnapshot?: () => Promise<string>;
  /** Renders a snapshot with the core contour filter (§7 edge map); best-effort. */
  edgeMap?: (dataUrl: string) => Promise<string>;
  onAttachmentsChanged?: () => void;
  /** A reply picture's decoded size; one that throws or passes replyImages.maxSide is dropped. */
  measurePicture?: (img: import('../client.js').ChatImage) => Promise<{ width: number; height: number }>;
}

export interface ChatController {
  /** [{ role, text, images? }] — the canonical wire shape, bounded to HISTORY_LIMIT. */
  history: ChatMessage[];
  /** Pending for the next send. */
  attachments: Attachment[];
  /** The current working-video attachment (frame ops valid), or null. */
  readonly videoInput: Attachment | null;
  /** True while a send is running; a second send rejects with chatBusyError(). */
  readonly busy: boolean;
  /** Images are downscaled now, videos sampled into frames; throws past MAX_ATTACHMENTS. */
  addAttachment(file: File): Promise<Attachment>;
  addImageDataUrl(dataUrl: string, name?: string): Attachment;
  removeAttachment(i: number): void;
  /** History, queued attachments and the working-video binding go; settings and image stay. */
  clearConversation(): void;
  /** Replace the conversation with a RESTORED one (§12): text-only turns. */
  seedHistory(messages: ReadonlyArray<{ role?: string; text?: string }> | null | undefined): void;
  setAttachmentUse(i: number, use: Attachment['use']): void;
  /** Retry: re-queue the drained analyze-attachments into an EMPTY queue. */
  requeueLastTurnAttachments(): void;
  /** One turn: replay → client.chat → parseOpPlan → executeOpPlan (+ the §7 continuation). */
  /** `refuseEdits`: why this turn may change nothing; its plan then does not run and the reason joins the reply. A paired guest's turn passes `{ peer, note, ops }`: only `ops` may run, and its text is never the user's own. `card`: the text is the labels of picked `ask` options, so the §10 echo guard never reads the turn as typed. */
  send(text: string, opts?: { signal?: AbortSignal; refuseEdits?: string | TurnRefusal | PeerTurn; attachments?: PeerAttachment[]; card?: boolean }): Promise<TurnResult>;
}

export declare const createChatController: (opts: ChatControllerOptions) => ChatController;
export declare const CHAT_BUSY_MESSAGE: string;
/** Prefixed to a paired guest's words as the model reads them (§6c): a new request, never an answer to the host's open card. */
export declare const GUEST_TURN_MARK: string;
/** The refusal of a send while a turn runs; `busy` is true. */
export declare const chatBusyError: () => Error & { busy: true };
