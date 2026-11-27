#pragma once
// A pairing's shared chat over the window's one chat (contracts/pair/pair-contract.md §6c): as host its rows go
// to the guests and their messages are answered in turn; as guest the host's transcript shows in place of its
// own, which is set aside and put back. Browser twin: browser/js/llm/chat/pairChat.js.
#include "PairChat.hpp"
#include "session/ChatSessionController.hpp"

#include <QHash>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

class QLabel;

namespace stencil::gui {

  class ChatDock;
  class ChatSessionController;
  class PairController;

  class ChatShare : public QObject {
   public:
    struct Hooks {
      std::function<bool()> viewing;      // this editor views a host's project (§6b)
      std::function<QString()> hostName;  // the name this host's own messages go out under
      std::function<bool()> hasAssistant; // this host has an assistant set up (its status before a probe says)
      std::function<void(const QString& why)> lockSettings;   // greys the assistant settings with why ('' frees them)
      std::function<bool()> showsShared;  // as host, the editor shows a project it shares
    };
    ChatShare(PairController* pairing, ChatSessionController* chat, ChatDock* dock, Hooks hooks, QObject* parent);

    // What a viewer's assistant turn says instead of changing anything (§6b).
    static QString viewerOwnNote(const QString& host);
    static QString viewerGuestNote(const QString& name);
    // What a guest's turn says for a plan beyond `chat.guestOps`, or while the editor shows an unshared project (§6c).
    static QString guestOpsNote(const QString& name);
    static QString unsharedNote(const QString& name);
    static QString goneNote(const QString& name);
    // A guest's name as its rows show it: "<name> (guest)" when it is the host's own name.
    static QString guestBy(const QString& name, const QString& hostName);

   private:
    struct Post {
      int id = 0;
      QString name, text;
      QList<QImage> images;
      qint64 serial = 0;
      bool ready = true;
    };
    void syncHost();
    void reshare();
    void sendRows();
    void drain();
    std::function<ChatSessionController::Judged()> judgeOf(const Post& p);
    void abortGuestTurn();
    void show();
    void putBack();
    void onEntry(const stencil::net::pair::PairChatEntry& e);
    void trim();
    // Pictures (ChatSharePictures.cpp): a row's registered with the host once, a guest's message with its
    // composer's attached, and an entry's read from the host onto its card.
    QList<stencil::net::pair::PairChatImageRef> shareImages(const QList<QImage>& images);
    void takePost(Post post, const QList<stencil::net::pair::PairChatImage>& images);
    bool postShared(const QString& text);
    void showPictures(QWidget* card, const QList<stencil::net::pair::PairChatImageRef>& refs, bool above);
    void holdPicture(const QPointer<QLabel>& place, qint64 bytes);

    QPointer<PairController> pairing;
    QPointer<ChatSessionController> chat;
    QPointer<ChatDock> dock;
    Hooks h;
    // Host: each row's entry id by the row's serial, the wire JSON last sent under each id, the pending
    // entry's id, and the guests' queue (the host caps how many wait: caps.maxChatPending).
    bool sharing = false;
    qint64 seq = 0;
    QHash<qint64, qint64> idOf;
    QHash<qint64, QString> sent;
    QHash<qint64, QList<stencil::net::pair::PairChatImageRef>> imagesOf;   // by serial, registered as first sent
    qint64 pendingId = 0;
    QList<Post> queue;
    int running = 0;   // the guest whose turn the chat is answering, 0 for none
    qint64 posts = 0;
    // Guest: its own chat set aside, and which of the host's entries are on show (id → still pending),
    // oldest first in `order`: the last caps.maxChatEntries of them, whatever a host sends.
    std::optional<QJsonObject> mine;
    QHash<qint64, bool> shown;
    QList<qint64> order;
    QList<QPair<QPointer<QLabel>, qint64>> held;   // the host's pictures on show, oldest first, and their bytes
    qint64 heldBytes = 0;
  };

}  // namespace stencil::gui
