#pragma once
// The host's end of a pairing: each joining link's hello judged by its invite's secret, its requests
// answered by the responder, every store event fanned out to every welcomed guest.
// Browser twin: browser/js/net/pair/host/guests.js (PairHost).
#include "PairChat.hpp"
#include "PairEndpoint.hpp"
#include "PairHostStore.hpp"
#include "PairResponder.hpp"

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QString>
#include <algorithm>
#include <functional>
#include <optional>

class QTimer;

namespace stencil::net::pair {

  class PairHost : public QObject {
    Q_OBJECT
   public:
    struct LinkOptions {
      // The invite's, the one thing that lets a guest in (§5).
      QString secret;
      // The host's own guest: welcomed without a secret, never counted against `maxGuests`.
      bool own = false;
      // The digits this host and this guest both show (§8); empty where the link has none.
      QString verification;
      // What the guest may do (§6b), read as it is welcomed so a choice made meanwhile counts; unset = the default.
      std::function<QString()> access;
      Timing timing = config().timing;
      Caps caps = config().caps;
    };
    struct GuestView {
      QString name;
      bool own = false;
      QString kind;
      QString verification;
      int id = 0;   // this host's number for the link, never reused while it hosts
      QString access;   // `edit` or `view` (§6b)
    };

    PairHost(PairHostStore* store, const QString& name, QObject* parent);
    ~PairHost() override;

    // Welcomed guests, the host's own included.
    QList<GuestView> guests() const;
    int linkCount() const { return int(guestList.size()); }
    // Links of guests but the host's own, welcomed or still awaiting their hello: each holds a place (§8).
    int guestLinks() const {
      return int(std::count_if(guestList.begin(), guestList.end(), [](const Guest* g) { return !g->opts.own; }));
    }
    // What every guest's unfinished requests hold together, the host's own aside (§4).
    qint64 heldBytes() const { return pool; }

    // The host takes the link and deletes it once it ends; false when it was refused at once.
    bool addLink(PairLink* link, const LinkOptions& opts);
    // Sets what guest `id` may do (§6b) and tells that guest alone; false for the own guest, an id gone
    // already or a word the contract does not name.
    bool setAccess(int id, const QString& access);
    // Ends guest `id`'s link alone with `code` (§5); false for the own guest or an id gone already.
    bool remove(int id, const QString& code = QStringLiteral("removed"));
    // Leads every guest but the own to `f` (§6a), and each one welcomed later; nullopt stops leading.
    void focus(const std::optional<PairFocus>& f);
    // §6c: `entries` (oldest first) becomes the shared transcript, every guest's restarting
    // from it; nullopt stops sharing. One entry added or changed while it shares; dropped while it does not.
    void shareChat(const std::optional<QList<PairChatEntry>>& entries);
    void chatEntry(const PairChatEntry& e);
    bool chatShared() const { return chat.has_value(); }
    // The app answered or dropped one of guest `guestId`'s messages: its place among caps.maxChatPending and
    // caps.maxChatPendingPerGuest is free. A guest gone frees all of its own.
    void chatAnswered(int guestId);
    // Whether the host's assistant answers (§6c `chatStatus`): sent while it shares, and after each transcript.
    void chatStatus(bool ready);
    // §6c pictures: one an entry will show, kept under the id returned, the oldest going past the store's
    // caps.maxChatImageStore; each leaves with the last entry naming it, and all go when sharing stops.
    QString addChatImage(const PairChatImage& img);
    std::optional<PairChatImage> chatImage(const QString& id) const;
    int chatImageCount() const { return int(chatImageOrder.size()); }
    // Every link closed, the store no longer followed.
    void close(const QString& code = QStringLiteral("leaving"));

   signals:
    void joined(const GuestView& guest);
    void left(const GuestView& guest, const QString& code);
    void accessChanged(const GuestView& guest);
    // A guest deleted one of a shared project's files (`kind`); `project` is its name.
    void fileRemoved(const GuestView& guest, const QString& projectId, const QString& kind, const QString& project);
    // A guest's message to the shared chat (§6c).
    void chatPosted(const GuestView& guest, const QString& text, const QList<stencil::net::pair::PairChatImage>& images);

   private:
    // A child of its endpoint: a send that drops the guest leaves it valid for the callers up the stack.
    struct Guest : QObject {
      PairEndpoint* ep = nullptr;
      QTimer* helloTimer = nullptr;
      LinkOptions opts;
      int id = 0;
      QString name;
      QString kind;
      bool welcomed = false;
      QString access;
      QStringList tokens;
      // Response streams the guest cancelled while their frames were still queued.
      QSet<quint32> cancelled;
      quint32 nextEvent = 2;
      qint64 held = 0;   // its share of `pool`
    };

    Guest* find(const PairEndpoint* ep) const;
    QString hold(Guest* g, qint64 delta);
    void onMessage(Guest* g, const PairMessage& m);
    void hello(Guest* g, const QJsonObject& hello);
    void welcome(Guest* g);
    void broadcast(const QJsonObject& msg, bool own = true);
    void send(Guest* g, const QJsonObject& msg);
    void drop(Guest* g, const QString& code);
    void keepChat(const QJsonObject& msg);
    void pruneChatImages(bool all = false);
    void sendChat(Guest* g);
    PairChatHook chatHook(const Guest* g);
    static GuestView viewOf(const Guest* g) { return {g->name, g->opts.own, g->kind, g->opts.verification, g->id, g->access}; }

    QPointer<PairHostStore> store;
    QString name;
    QString linkId;
    QList<Guest*> guestList;
    int lastGuestId = 0;
    std::optional<PairFocus> lead;
    std::optional<QList<QJsonObject>> chat;   // the shared transcript's wire entries, oldest first (§6c)
    bool chatReady = false;
    QHash<int, int> chatWaiting;   // guest id -> its messages raised by chatPosted and not yet chatAnswered
    qint64 pool = 0;   // bytes the guests' unfinished requests hold together (§4)
    QHash<QString, PairChatImage> chatImages;
    QStringList chatImageOrder;   // oldest first
    qint64 chatImageBytes = 0;
  };

}  // namespace stencil::net::pair
