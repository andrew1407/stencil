// Shapes for popup/assistant/msgMenu.js — per-message context menu: Copy / Insert / Resend.
import type { Attachment } from '../../llm/chatController.js';
import type { MsgMenuLead } from '../../lib/chat/msgMenu.js';

export declare function wireMsgMenu(opts: {
  transcriptEl: HTMLElement;
  inputEl: HTMLTextAreaElement;
  msgMeta: WeakMap<Element, { text: string; resendText?: string; attachments?: Attachment[]; card?: boolean }>;
  send: (text: string, attachments?: Attachment[]) => Promise<void>;
  state: { busy: boolean; addMsgMenuBtn: (el: Element) => void;
    /** The entries a pictured reply's menu leads with. */
    pictureMenuLead?: (target: Record<string, unknown>) => MsgMenuLead[] };
}): void;
