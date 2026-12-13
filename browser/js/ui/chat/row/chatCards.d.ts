import type { Attachment } from '../../../llm/chat/controller.js';
import type { AskPreview, PlanAsk, VariantResult } from '../../../llm/plan/opPlan.js';

/** `gone` marks a paired host's picture it no longer holds (contracts/pair §6c): an empty place, `name` saying so. */
export declare const chatAttachmentStrip: (attachments: readonly (Attachment & { gone?: boolean })[]) => HTMLElement;

/** `gone`: an empty place, `label` saying so, nothing to download or open. */
export declare const chatResultCard: (r: VariantResult & { gone?: boolean }) => HTMLElement;

/** The model's §11 `ask`; submitting sends the answer as the user's next turn — `card` when it is the picked
 *  options' labels (the model's words), false when the user typed it at the card. */
export declare const chatAskCard: (
  ask: PlanAsk, opts?: { onSubmit?: (answer: string, from: { card: boolean }) => void; previews?: readonly AskPreview[] },
) => HTMLElement;

export declare const chatReconnectButton: (serverUrl: string, onReconnect?: (url: string) => void) => HTMLElement;

export declare const chatConfigureButton: (onBeforeOpen?: () => void) => HTMLElement;
