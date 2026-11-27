// ChatShare's guest side (contracts/pair/pair-contract.md §6c): the host's transcript shown in place of this
// editor's own chat, which is set aside and put back. Browser twin: browser/js/llm/chat/pairChat.js.
#include "ChatDock.hpp"
#include "ChatShare.hpp"
#include "PairController.hpp"
#include "chatDockShared.hpp"
#include "session/ChatSessionController.hpp"

#include <algorithm>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  void ChatShare::show() {
    const bool first = !mine;
    if (first) mine = chat->buildActiveChatDoc();
    shown.clear();
    order.clear();
    chat->holdOwnChat = false;
    chat->restoreChatFromDoc(QJsonObject());   // its own rows leave as the motion mode moves any
    chat->holdOwnChat = true;
    if (first) chat->heldDoc = *mine;
    if (first) chat->sharedAssistant = ChatSessionController::SharedAssistant{pairing->state().peerName, std::nullopt};
    chat->refreshLlmStatus();
    if (h.lockSettings) h.lockSettings(chat->assistantLock());
    chat->sendElsewhere = [this](const QString& text) { return postShared(text); };
  }

  void ChatShare::putBack() {
    if (!mine) return;
    const QJsonObject own = chat->heldDoc;   // its own, or a project's opened meanwhile
    mine.reset();
    shown.clear();
    order.clear();
    held.clear();
    heldBytes = 0;
    chat->sendElsewhere = nullptr;
    chat->holdOwnChat = false;
    chat->heldDoc = QJsonObject();
    chat->restoreChatFromDoc(own);
    chat->sharedAssistant.reset();
    chat->refreshLlmStatus();
    if (h.lockSettings) h.lockSettings(QString());
  }

  void ChatShare::onEntry(const pair::PairChatEntry& e) {
    if (!mine || !dock) return;
    const auto at = shown.find(e.id);
    if (at != shown.end() && !at.value()) return;   // a settled entry stays as it was shown
    const bool known = at != shown.end();
    if (!known) order.append(e.id);
    if (e.pending) {
      if (!known) dock->showPending();
      shown[e.id] = true;
      return trim();
    }
    if (known) dock->clearPending();
    shown[e.id] = false;
    const bool user = e.role == QLatin1String("user");
    if (user) dock->setProperty(chatdock::NEXT_BY_PROPERTY, e.by);
    showPictures(user ? dock->appendUser(e.text) : dock->appendAssistant(e.text, {}), e.images, user);
    if (user) chat->chatMirrorFrom(e.by, e.text);
    else chat->chatMirror(QStringLiteral("Assistant"), e.text, false);
    trim();
  }

  // The transcript is the last caps.maxChatEntries entries (§6c): past them the oldest leaves, its card with it.
  void ChatShare::trim() {
    const int cap = std::max(1, pair::config().caps.maxChatEntries);
    while (order.size() > cap) shown.remove(order.takeFirst());
    dock->trimCards(cap);
  }

}  // namespace stencil::gui
