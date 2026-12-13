#include "PairSession.hpp"
#include "ServerClient.hpp"

#include <QUrl>
#include <QJsonDocument>
#include <QUuid>

namespace stencil::net::pair {

  PairSession::PairSession(ConnectionManager* connections, const QString& name, const QString& clientId,
                           QObject* parent)
      : QObject(parent), connections(connections), name(cleanPeerName(name)),
        clientId(clientId.isEmpty() ? QStringLiteral("c_") + QUuid::createUuid().toString(QUuid::Id128).left(8)
                                    : clientId) {}

  PairSession::~PairSession() { leave(); }

  void PairSession::setStatus(Status s) {
    status = s;
    emit statusChanged();
  }

  ServerClient* PairSession::ownClient() const {
    return role == Role::HOST && isActive() && connections && !address.isEmpty() ? connections->find(address) : nullptr;
  }

  QList<PairHost::GuestView> PairSession::peers() const {
    QList<PairHost::GuestView> out;
    if (pairHost)
      for (const PairHost::GuestView& g : pairHost->guests())
        if (!g.own) out << g;
    return out;
  }

  void PairSession::connectOver(PairTunnel* over, std::function<void(ServerClient*)> done) {
    auto* client = new ServerClient(over->getAddress(), over->transport());
    connecting = client;
    client->connectAsync(QString(), [this, client, done = std::move(done)](bool ok) {
      connecting = nullptr;
      // As ConnectionManager::dial drops a client its handshake refused, inside its own answer.
      if (!ok || leaving || !connections) {
        delete client;
        done(nullptr);
        return;
      }
      done(client);
    });
  }

  void PairSession::host(const QList<PairEntry>& entries, PairBacking backing,
                         std::function<void(bool, QString)> done) {
    if (role != Role::NONE) return done(false, QStringLiteral("already pairing"));
    role = Role::HOST;
    hostStore = new PairHostStore(std::move(backing), this);
    for (const PairEntry& e : entries) hostStore->share(e);
    pairHost = new PairHost(hostStore, name, this);
    // A guest's own coming, change and going is told; the whole pairing ending is not each guest's.
    const auto told = [this](const QString& type, const PairHost::GuestView& g, const QString& code) {
      if (!leaving && !g.own) emit peer(type, g, code);
      emit statusChanged();
    };
    connect(pairHost, &PairHost::joined, this, [told](const PairHost::GuestView& g) { told(QStringLiteral("joined"), g, QString()); });
    connect(pairHost, &PairHost::left, this, [told](const PairHost::GuestView& g, const QString& code) { told(QStringLiteral("left"), g, code); });
    connect(pairHost, &PairHost::accessChanged, this, [told](const PairHost::GuestView& g) { told(QStringLiteral("access"), g, QString()); });
    connect(pairHost, &PairHost::chatPosted, this, &PairSession::chatPosted);
    connect(pairHost, &PairHost::fileRemoved, this, &PairSession::fileRemoved);
    const auto [hostEnd, guestEnd] = loopbackPair(this);
    PairHost::LinkOptions own;
    own.own = true;
    pairHost->addLink(hostEnd, own);
    PairTunnel::Options mine{name, clientId, QString()};
    mine.own = true;
    tunnel = new PairTunnel(guestEnd, mine, this);
    connect(tunnel, &PairTunnel::ended, this, [this] { leave(QStringLiteral("linkLost")); });
    tunnel->open([this, done](bool ok, const QString& code) {
      if (!ok || leaving) {
        leave(code);
        return done(false, code);
      }
      connectOver(tunnel, [this, done](ServerClient* c) {
        if (!c) {
          leave(QStringLiteral("linkLost"));
          return done(false, QStringLiteral("linkLost"));
        }
        const QString base = c->getBase();
        if (!connections->adopt(c)) {
          leave(QStringLiteral("refused"));
          return done(false, QStringLiteral("already connected"));
        }
        address = base;
        setStatus(Status::HOSTING);
        done(true, address);
      });
    });
  }

  bool PairSession::addGuestLink(PairLink* link, const PairHost::LinkOptions& opts) {
    if (role != Role::HOST || !isActive() || !pairHost) {
      link->setParent(this);
      link->close(QStringLiteral("refused"));
      link->deleteLater();
      return false;
    }
    PairHost::LinkOptions guest = opts;
    guest.own = false;
    return pairHost->addLink(link, guest);
  }

  bool PairSession::removeGuest(int id) { return role == Role::HOST && isActive() && pairHost && pairHost->remove(id); }
  bool PairSession::setGuestAccess(int id, const QString& access) {
    return role == Role::HOST && isActive() && pairHost && pairHost->setAccess(id, access);
  }

  bool PairSession::share(const PairEntry& entry) { return !hostStore || !hostStore->share(entry).isEmpty(); }

  bool PairSession::unshare(const QString& id) { return hostStore && hostStore->unshare(id); }

  void PairSession::focus(const std::optional<PairFocus>& f) {
    if (pairHost) pairHost->focus(f);
  }

  void PairSession::shareChat(const std::optional<QList<PairChatEntry>>& entries) {
    if (pairHost) pairHost->shareChat(entries);
  }

  void PairSession::chatEntry(const PairChatEntry& e) {
    if (pairHost) pairHost->chatEntry(e);
  }

  void PairSession::chatAnswered(int guestId) {
    if (pairHost) pairHost->chatAnswered(guestId);
  }

  void PairSession::postChat(const QString& text, std::function<void(int)> done, const QList<PairChatImage>& images) {
    // The connection's token as it stands now: a re-mint retires the one it joined with.
    const ServerClient* client = connections ? connections->find(address) : nullptr;
    if (role != Role::GUEST || !tunnel || !client) return done(0);
    tunnel->request({"POST", QUrl(address + QStringLiteral("/pair/chat")), chatPostBody(text, images),
                     QStringLiteral("application/json"), client->getToken(), {}},
                    [done](TransportReply r) { done(r.status); });
  }

  void PairSession::fetchChatImage(const QString& id, std::function<void(int, QByteArray)> done) {
    const ServerClient* client = connections ? connections->find(address) : nullptr;
    if (role != Role::GUEST || !tunnel || !client || !isChatImageId(id)) return done(0, QByteArray());
    tunnel->request({"GET", QUrl(address + QStringLiteral("/pair/chat/images/") + id), {}, {}, client->getToken(), {}},
                    [done](TransportReply r) { done(r.status, r.body); });
  }

  void PairSession::join(PairLink* link, const QString& secret, std::function<void(bool, QString)> done) {
    link->setParent(this);
    if (role != Role::NONE) {
      link->close(QStringLiteral("refused"));
      link->deleteLater();
      return done(false, QStringLiteral("already pairing"));
    }
    role = Role::GUEST;
    setStatus(Status::JOINING);
    tunnel = new PairTunnel(link, {name, clientId, secret}, this);
    connect(tunnel, &PairTunnel::ended, this, [this](const QString& code) { leave(code); });
    connect(tunnel, &PairTunnel::focused, this, &PairSession::focused);
    connect(tunnel, &PairTunnel::accessChanged, this, &PairSession::statusChanged);
    connect(tunnel, &PairTunnel::chatShared, this, &PairSession::chatShared);
    connect(tunnel, &PairTunnel::chatEntryArrived, this, &PairSession::chatEntryArrived);
    connect(tunnel, &PairTunnel::chatReady, this, &PairSession::chatReady);
    connect(tunnel, &PairTunnel::projectUpdated, this, [this](const QString& id, qint64, bool deleted) {
      if (deleted) emit dropped(id);
    });
    tunnel->open([this, done](bool ok, const QString& code) {
      if (!ok || leaving) {
        leave(code);
        return done(false, code);
      }
      connectOver(tunnel, [this, done](ServerClient* c) {
        if (!c || !isActive()) {
          delete c;
          leave(QStringLiteral("linkLost"));
          return done(false, QStringLiteral("linkLost"));
        }
        const QString base = c->getBase();
        if (!connections->adopt(c)) {
          leave(QStringLiteral("refused"));
          return done(false, QStringLiteral("already connected"));
        }
        peerName = tunnel->getHostName();
        address = base;
        setStatus(Status::JOINED);
        done(true, address);
      });
    });
  }

  void PairSession::leave(const QString& code) {
    if (leaving || status == Status::ENDED || (role == Role::NONE && status == Status::IDLE)) return;
    leaving = true;
    if (!address.isEmpty() && connections) connections->disconnectFrom(address);
    delete std::exchange(connecting, nullptr);
    if (tunnel) {
      tunnel->disconnect(this);
      tunnel->close(code);
      std::exchange(tunnel, nullptr)->deleteLater();
    }
    if (pairHost) {
      pairHost->disconnect(this);
      pairHost->close(code);
      std::exchange(pairHost, nullptr)->deleteLater();
    }
    if (hostStore) std::exchange(hostStore, nullptr)->deleteLater();
    endCode = code;
    leaving = false;
    setStatus(Status::ENDED);
  }

}  // namespace stencil::net::pair
