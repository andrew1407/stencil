#pragma once
// One pairing as the app holds it: as host, the store, the responder's host and the host's own
// guest connection; as guest, the tunnel and its connection — each adopted into the
// ConnectionManager, all given back by leave(). Browser twin: browser/js/net/pair/session.js.
#include "PairHost.hpp"
#include "PairTunnel.hpp"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>

namespace stencil::net {
  class ConnectionManager;
  class ServerClient;
}

namespace stencil::net::pair {

  class PairSession : public QObject {
    Q_OBJECT
   public:
    enum class Role { NONE, HOST, GUEST };
    enum class Status { IDLE, HOSTING, JOINING, JOINED, ENDED };

    PairSession(ConnectionManager* connections, const QString& name, const QString& clientId, QObject* parent);
    ~PairSession() override;

    Role getRole() const { return role; }
    Status getStatus() const { return status; }
    bool isActive() const { return status == Status::HOSTING || status == Status::JOINING || status == Status::JOINED; }
    // The pair address the connection is adopted under; empty until it is live.
    const QString& getAddress() const { return address; }
    // As host, the own guest's client: the host writes a shared project through its responder too (§1).
    ServerClient* ownClient() const;
    const QString& getPeerName() const { return peerName; }
    const QString& getEndCode() const { return endCode; }
    // As guest, what the host lets it do (§6b); `edit` otherwise.
    QString getAccess() const { return tunnel ? tunnel->getAccess() : QStringLiteral("edit"); }   // no guest link: no limit
    PairHostStore* store() const { return hostStore; }
    // The joined guests, the host's own left out.
    QList<PairHost::GuestView> peers() const;
    // As host, links of guests welcomed or still awaiting their hello (PairHost::guestLinks).
    int guestLinks() const { return pairHost ? pairHost->guestLinks() : 0; }

    // Hosting starts with the shared entries; `done(true, address)` once the own guest's connection
    // is live in the manager.
    void host(const QList<PairEntry>& entries, PairBacking backing, std::function<void(bool ok, QString address)> done);
    // A joining link, let in by the invite's `secret`. The session takes it.
    bool addGuestLink(PairLink* link, const PairHost::LinkOptions& opts);
    // As host, guest `id` (PairHost::GuestView::id) leaves with `removed`; the pairing stays.
    bool removeGuest(int id);
    // As host, sets what guest `id` may do (§6b) and tells it; false for no such guest or word.
    bool setGuestAccess(int id, const QString& access);
    // False only when the host refused the record, over caps.maxRecordBytes (§6).
    bool share(const PairEntry& entry);
    bool unshare(const QString& id);
    // As host, where the guests' editors are led (§6a); nullopt stops leading.
    void focus(const std::optional<PairFocus>& f);
    // §6c, as host: the shared transcript (nullopt stops sharing) and one entry added or changed.
    void shareChat(const std::optional<QList<PairChatEntry>>& entries);
    void chatEntry(const PairChatEntry& e);
    // As host: one of the guests' chat messages was answered or dropped (PairHost::chatAnswered).
    void chatAnswered(int guestId);
    void chatStatus(bool ready) { if (pairHost) pairHost->chatStatus(ready); }
    bool sharesChat() const { return pairHost && pairHost->chatShared(); }
    // §6c, as host: a picture an entry will show, under the id returned ('' while not hosting).
    QString addChatImage(const PairChatImage& img) { return pairHost ? pairHost->addChatImage(img) : QString(); }
    // §6c, as guest: a message to the host's shared chat with its pictures; `done` with the answer's status (0: none).
    void postChat(const QString& text, std::function<void(int status)> done, const QList<PairChatImage>& images = {});
    // §6c, as guest: one picture of the host's transcript, `done(status, bytes)` — 404 once the host no longer holds it.
    void fetchChatImage(const QString& id, std::function<void(int status, QByteArray bytes)> done);

    // Joining a host over `link` (the session takes it); `done(true, address)` once the tunnel's
    // connection is live in the manager, `done(false, code)` otherwise.
    void join(PairLink* link, const QString& secret, std::function<void(bool ok, QString result)> done);

    // Everything this pairing took is given back: the connection, links, timers, the host's store.
    void leave(const QString& code = QStringLiteral("leaving"));

   signals:
    void statusChanged();
    // As guest, where the host's editor leads (§6a); `projectId` empty while it shows none.
    void focused(const QString& projectId, const QString& name);
    // As guest, the host stopped sharing `projectId` (§6 `deleted`).
    void dropped(const QString& projectId);
    // As host, a guest (never the own) `joined`, changed `access` or `left` with `code`; quiet while the pairing ends.
    void peer(const QString& type, const PairHost::GuestView& guest, const QString& code);
    // As host: a guest deleted one of a shared project's files (PairHost::fileRemoved).
    void fileRemoved(const PairHost::GuestView& guest, const QString& projectId, const QString& kind, const QString& project);
    // §6c: as guest the host's shared chat on or off and its entries; as host a guest's message.
    void chatShared(bool on);
    void chatEntryArrived(const stencil::net::pair::PairChatEntry& entry);
    void chatReady(bool ready);
    void chatPosted(const PairHost::GuestView& guest, const QString& text, const QList<stencil::net::pair::PairChatImage>& images);

   private:
    void setStatus(Status s);
    // The tunnel's ServerClient, handshaken; `done(nullptr)` when the handshake failed.
    void connectOver(PairTunnel* tunnel, std::function<void(ServerClient*)> done);

    QPointer<ConnectionManager> connections;
    QString name;
    QString clientId;
    Role role = Role::NONE;
    Status status = Status::IDLE;
    QString address;
    QString peerName;
    QString endCode;
    PairHostStore* hostStore = nullptr;
    PairHost* pairHost = nullptr;
    PairTunnel* tunnel = nullptr;
    ServerClient* connecting = nullptr;
    bool leaving = false;
  };

}  // namespace stencil::net::pair
