// PairHost's shared chat (contracts/pair/pair-contract.md §6c): the transcript every guest but the own is
// sent while the host shares, capped at caps.maxChatEntries, the pictures its entries show, and a guest's message
// raised for the app to answer.
// Browser twin: browser/js/net/pair/host/guests.js shareChat / chatEntry.
#include "PairHost.hpp"

#include <QJsonArray>
#include <algorithm>
#include <QPointer>
#include <QSet>

namespace stencil::net::pair {

  namespace {
    constexpr int CHAT_IMAGE_ID_CHARS = 16;   // within chat.imageIdPattern's 8 to 32
  }  // namespace

  void PairHost::shareChat(const std::optional<QList<PairChatEntry>>& entries) {
    const bool was = chat.has_value();
    chat.reset();
    if (!entries) chatWaiting.clear();
    if (entries) {
      chat.emplace();
      for (const PairChatEntry& e : *entries) keepChat(chatEntryMessage(e));
    }
    pruneChatImages(!entries);
    if (!chat && !was) return;
    for (Guest* g : QList<Guest*>(guestList))
      if (g->welcomed && !g->ep->isClosed() && !g->opts.own) sendChat(g);
  }

  void PairHost::chatEntry(const PairChatEntry& e) {
    if (!chat) return;
    const QJsonObject msg = chatEntryMessage(e);
    keepChat(msg);
    pruneChatImages();
    broadcast(msg, false);
  }

  void PairHost::chatStatus(bool ready) {
    chatReady = ready;
    if (chat) broadcast(QJsonObject{{"type", "chatStatus"}, {"ready", ready}}, false);
  }

  // A later entry with the same id replaces it in its place (§6c); a new one is the newest.
  void PairHost::keepChat(const QJsonObject& msg) {
    const qint64 id = qint64(msg.value("id").toDouble());
    if (id < 1) return;
    const auto held = std::find_if(chat->begin(), chat->end(),
                                   [id](const QJsonObject& o) { return qint64(o.value("id").toDouble()) == id; });
    if (held != chat->end()) {
      *held = msg;
      return;
    }
    chat->append(msg);
    while (chat->size() > config().caps.maxChatEntries) chat->removeFirst();
  }

  void PairHost::chatAnswered(int guestId) {
    const auto it = chatWaiting.find(guestId);
    if (it != chatWaiting.end() && --it.value() <= 0) chatWaiting.erase(it);
  }

  // A picture past caps.maxChatImageBytes is never held (§6c): its id reads 404, so no guest is sent one.
  QString PairHost::addChatImage(const PairChatImage& img) {
    QString id;
    while (id.isEmpty() || chatImages.contains(id)) id = randomWord(CHAT_IMAGE_ID_CHARS);
    const Caps& caps = store ? store->caps() : config().caps;
    if (img.bytes.size() > caps.maxChatImageBytes) return id;
    chatImages.insert(id, img);
    chatImageOrder << id;
    chatImageBytes += img.bytes.size();
    while (chatImageBytes > caps.maxChatImageStore && !chatImageOrder.isEmpty())
      chatImageBytes -= chatImages.take(chatImageOrder.takeFirst()).bytes.size();
    return id;
  }

  std::optional<PairChatImage> PairHost::chatImage(const QString& id) const {
    const auto at = chatImages.constFind(id);
    if (!chat || at == chatImages.constEnd()) return std::nullopt;
    return at.value();
  }

  // What no entry of the transcript names any more leaves; every picture, once it is not shared.
  void PairHost::pruneChatImages(bool all) {
    QSet<QString> named;
    if (chat && !all)
      for (const QJsonObject& m : *chat)
        for (const QJsonValue& v : m.value("images").toArray()) named.insert(v.toObject().value("id").toString());
    for (const QString& id : QStringList(chatImageOrder)) {
      if (named.contains(id)) continue;
      chatImageOrder.removeOne(id);
      chatImageBytes -= chatImages.take(id).bytes.size();
    }
  }

  // A send that fails at once drops the guest inside the call, so each one checks it is still there.
  void PairHost::sendChat(Guest* g) {
    QPointer<PairEndpoint> ep(g->ep);
    send(g, QJsonObject{{"type", "chat"}, {"on", chat.has_value()}});
    if (!chat) return;
    for (const QJsonObject& msg : *chat) {
      if (!ep || !find(ep)) return;
      send(g, msg);
    }
    if (ep && find(ep)) send(g, QJsonObject{{"type", "chatStatus"}, {"ready", chatReady}});
  }

  PairChatHook PairHost::chatHook(const Guest* g) {
    const GuestView view = viewOf(g);
    QPointer<PairHost> self(this);
    return {[self] { return self && self->chat.has_value(); },
            [self, view](const QString& text, const QList<PairChatImage>& images) {
              if (!self) return;
              ++self->chatWaiting[view.id];
              emit self->chatPosted(view, text, images);
            },
            [self] {
              int n = 0;
              for (int w : self ? self->chatWaiting : QHash<int, int>()) n += w;
              return n;
            },
            [self, id = view.id] { return self ? self->chatWaiting.value(id) : 0; },
            [self](const QString& id) { return self ? self->chatImage(id) : std::optional<PairChatImage>(); }};
  }

}  // namespace stencil::net::pair
