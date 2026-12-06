// A reply's pictures across one turn (llm-chat.md §14): each round's kept images decoded under maxSide, the dropped
// line on the turn's one bubble, the pictures laid on it. History, the saved doc and the shared rows stay text.
#include "ChatSessionController.hpp"
#include "replyImages.hpp"

namespace stencil::gui {

  void ChatSessionController::takeReplyPictures(const llm::LlmReply& reply) {
    const llm::SettledPictures got = llm::settleReplyPictures(reply.images, llm::replyImageCaps().maxSide);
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
