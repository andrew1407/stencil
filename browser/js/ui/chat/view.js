// Shared assistant rendering (chat panel + context-menu chat): the same conversation
// (js/llm/chat/session.js) with the same DOM. Model output is DATA — every string lands
// via textContent, never innerHTML. Re-exports the pieces so callers keep one import.

export { CHAT_SUGGESTIONS, chatDropCueHtml, chatEmptyState, chatSuggestionsHtml, typingDots } from './empty.js';
export {
  SEND_TITLE, SEND_TITLE_PLAIN, VOICE_TITLE_LISTENING, VOICE_TITLE_PAUSED,
  chatComposerActionsHtml, createSendGesture, syncComposerControls, visibleChatMoreBtn, wireChatComposer, wireChatMoreMenu, wireChatSideToggle,
} from './composer/chatComposer.js';
export { wireComposerVoice } from './composer/chatComposerVoice.js';
export { shrinkWrapWidth } from './row/chatRowDom.js';
export { confirmClearTranscript, renderChatLog, stickToBottom, wireChatSuggestions } from './transcript.js';
export { trackPointer, wireInputSizer } from '../canvas/pointerTrack.js';
export { hideThumbPreview, wireThumbPreview } from '../popup/magnifier.js';
export { chatAskCard, chatAttachmentStrip, chatConfigureButton, chatReconnectButton } from './row/chatCards.js';
export { CHAT_ATTACHMENTS_EVENT, chatAttachmentChips, notifyAttachmentsChanged } from './composer/chatAttachmentChips.js';
export { CHAT_ROW_MENU_JUMP_GAP, chatRowMenuButton, chatRowMenuItems, rowMenuLiftFits, rowMenuLiftPx } from './row/chatRowMenuModel.js';
export { CHAT_POPUP_EVENT, chatPopupOpen, chatRowMenuOpen, touchMenuGesture, wireChatRowMenu } from './row/chatRowMenu.js';
export { replyPictureActions } from './row/pictureActions.js';
