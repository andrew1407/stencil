#pragma once
// The guest's end of a pairing: the hello, then ServerClient's requests carried as request and
// response streams, and the host's events raised as LiveFeed raises them, so the client is the
// ordinary one. Browser twin: browser/js/net/pair/tunnel.js (PairGuest).
#include "PairChat.hpp"
#include "PairEndpoint.hpp"
#include "RequestTransport.hpp"

#include <QHash>
#include <QString>
#include <functional>
#include <memory>

class QTimer;

namespace stencil::net::pair {

  class PairTunnel : public TransportFeed {
    Q_OBJECT
   public:
    struct Options {
      QString name;
      QString clientId;
      // The invite's; empty only on the host's own loopback link.
      QString secret;
      Timing timing = config().timing;
      Caps caps = config().caps;
      // The host's own loopback guest, whose answers it holds uncapped (§4).
      bool own = false;
    };

    // The tunnel takes the link and deletes it with itself.
    PairTunnel(PairLink* link, const Options& opts, QObject* parent);
    ~PairTunnel() override;

    bool isLive() const override { return welcomed && !ep->isClosed(); }
    bool isClosed() const { return ep->isClosed(); }
    // The pair address the host's welcome names; empty before it.
    const QString& getAddress() const { return address; }
    const QString& getHostName() const { return hostName; }
    // What the host lets this guest do (§6b): `edit` or `view`, from the welcome on.
    const QString& getAccess() const { return access; }
    int pendingCount() const { return int(pending.size()); }

    // `done(true, "")` on the welcome, `done(false, code)` on a bye, the link's end or the
    // `timing.helloTimeoutMs` wait (`idle`).
    void open(std::function<void(bool ok, const QString& code)> done);
    void request(const TransportRequest& req, std::function<void(TransportReply)> done);
    void close(const QString& code = QStringLiteral("leaving"));
    // A ServerClient body over this tunnel; it answers "the pairing has ended" once the tunnel is gone.
    std::unique_ptr<RequestTransport> transport();

   signals:
    void ended(const QString& code);
    // The host's editor (§6a), validated by focusOf; `projectId` empty while it shows none.
    void focused(const QString& projectId, const QString& name);
    // The host changed this guest's access (§6b).
    void accessChanged(const QString& access);
    // The host's shared chat (§6c), validated by chatEventOf: on or off, and one entry added or changed.
    void chatShared(bool on);
    void chatEntryArrived(const stencil::net::pair::PairChatEntry& entry);
    void chatReady(bool ready);   // whether the host's assistant answers (`chatStatus`)

   private:
    struct Pending {
      std::function<void(TransportReply)> done;
      QTimer* timer = nullptr;
      TransportRequest req;   // its method and path say whether its answer is parsed (§4)
    };

    void onMessage(const PairMessage& m);
    void onEvent(const QJsonObject& msg);
    void send(const TransportRequest& req, std::function<void(TransportReply)> done);
    void pump();
    void finish(quint32 stream, TransportReply reply);
    void onEnded(const QString& code);
    void settle(const QString& code);

    PairEndpoint* ep;
    Options opts;
    QHash<quint32, Pending> pending;
    struct Held {
      TransportRequest req;
      std::function<void(TransportReply)> done;
      QTimer* timer = nullptr;
    };
    // Requests held while `caps.maxStreams` are open (§4), oldest first; each times out as a sent one.
    QList<Held> waiting;
    std::function<void(bool, const QString&)> helloDone;
    QTimer* helloTimer;
    quint32 nextStream = 1;
    bool welcomed = false;
    bool dying = false;
    int sending = 0;   // depth of this tunnel's own sends on the stack
    bool settled = false;
    QString endCode;
    QString address;
    QString hostName;
    QString access = QStringLiteral("edit");   // §6b: a welcome without one is an editor's
  };

}  // namespace stencil::net::pair
