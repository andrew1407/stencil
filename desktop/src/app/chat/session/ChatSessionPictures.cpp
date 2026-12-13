// A reply's pictures across one turn (llm-chat.md §14): each round's kept images decoded under maxSide, the dropped
// line on the turn's one bubble, the pictures laid on it. History, the saved doc and the shared rows stay text.
#include "ChatSessionController.hpp"
#include "replyImages.hpp"
#include "mainWindowChatParts.hpp"
#include "CanvasWidget.hpp"

namespace stencil::gui {

  // A model that already rejected images this session stops receiving the auto-attached working image.
  bool ChatSessionController::attachWorkingImage(llm::ChatMessage& user, const QString& llmKey) {
    const bool textOnlyModel = !chatTextOnlyKey.isEmpty() && chatTextOnlyKey == llmKey;
    if (textOnlyModel || !chatDock->useCurrentImage() || !canvas->hasImage() || (user.peer && !turnPicture)) return false;
    // Re-encode only when the rendered pixels changed (digest match reuses the downscale + PNG + base64).
    const QImage rendered = canvas->renderToImage(/*withOverlay=*/true);
    const QByteArray digest = imageDigest(rendered);
    if (digest != chatImageDigest) {
      chatImageEncoded = encodeChatImage(rendered);
      chatEdgeMapEncoded = encodeEdgeMap(rendered);
      chatImageDigest = digest;
    }
    user.images.append(chatImageEncoded);
    return true;
  }

  void ChatSessionController::takeReplyPictures(const llm::LlmReply& reply) {
    const llm::ReplyImageCaps& caps = llm::replyImageCaps();
    const llm::SettledPictures got = llm::settleReplyPictures(reply.images, caps.maxSide, caps.maxPixels);
    turnPictures.pictures += got.pictures;
    turnPictures.dropped += got.dropped + reply.dropped;
  }

  QStringList ChatSessionController::withPicturesNote(const QStringList& warnings) const {
    const QString note = llm::droppedPicturesNote(turnPictures.dropped);
    return note.isEmpty() ? warnings : warnings + QStringList{note};
  }

  void ChatSessionController::showTurnPictures(QWidget* card) {
    addReplyPictures(card, turnPictures.pictures, pictureActions, turnPictures.dropped);
    turnPictures = llm::SettledPictures{};
  }

}  // namespace stencil::gui
