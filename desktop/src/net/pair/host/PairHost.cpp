#include "PairHost.hpp"
#include "PairResponder.hpp"

#include <QPointer>
#include <QTimer>

namespace stencil::net::pair {

  namespace {
    constexpr int LINK_ID_CHARS = 12;   // within address.linkIdPattern

    // Constant time over the longer of the two.
    bool sameSecret(const QString& a, const QString& b) {
      const QByteArray x = a.toUtf8(), y = b.toUtf8();
      int diff = int(x.size() ^ y.size());
      for (qsizetype i = 0; i < std::max(x.size(), y.size()); ++i)
        diff |= (i < x.size() ? uchar(x[i]) : 0) ^ (i < y.size() ? uchar(y[i]) : 0);
      return diff == 0;
    }

    QJsonObject focusMessage(const PairFocus& f) {
      return {{"type", "focus"}, {"projectId", f.projectId.isEmpty() ? QJsonValue() : QJsonValue(f.projectId)}, {"name", f.name}};
    }
  }  // namespace

  PairHost::PairHost(PairHostStore* store, const QString& name, QObject* parent)
      : QObject(parent), store(store), name(cleanPeerName(name)), linkId(randomWord(LINK_ID_CHARS)) {
    connect(store, &PairHostStore::projectEvent, this, [this](const QJsonObject& msg) { broadcast(msg); });
  }

  PairHost::~PairHost() { close(); }

  QList<PairHost::GuestView> PairHost::guests() const {
    QList<GuestView> out;
    for (const Guest* g : guestList)
      if (g->welcomed) out << viewOf(g);
    return out;
  }

  PairHost::Guest* PairHost::find(const PairEndpoint* ep) const {
    for (Guest* g : guestList)
      if (g->ep == ep) return g;
    return nullptr;
  }

  bool PairHost::addLink(PairLink* link, const LinkOptions& opts) {
    link->setParent(this);
    if (guestList.size() >= config().caps.maxGuests + 1) {
      link->close(QStringLiteral("tooManyGuests"));
      link->deleteLater();
      return false;
    }
    auto* g = new Guest;
    g->opts = opts;
    g->id = ++lastGuestId;
    g->kind = link->kind();
    guestList << g;
    PairEndpoint::Hooks hooks;
    hooks.admitted = [g] { return g->welcomed; };
    hooks.onMessage = [this, g](const PairMessage& m) { onMessage(g, m); };
    hooks.onClose = [this, g](const QString& code) { drop(g, code); };
    // §4: a viewer's write keeps none of its body; what guests buffer and what waits for them is bounded.
    hooks.wanted = [g](const QJsonObject& head) {
      return g->opts.own || g->access != QLatin1String("view") ||
             viewerMay(head.value("method").toString(), head.value("path").toString());
    };
    hooks.hold = [this, g](qint64 delta, qint64) { return g->opts.own ? QString() : hold(g, delta); };
    hooks.backlogCap = opts.own ? 0 : opts.caps.maxGuestBytes;
    g->ep = new PairEndpoint(link, Role::HOST, opts.caps, opts.timing, std::move(hooks), this);
    g->setParent(g->ep);
    g->helloTimer = new QTimer(g->ep);
    g->helloTimer->setSingleShot(true);
    connect(g->helloTimer, &QTimer::timeout, g->ep, [ep = g->ep] { ep->close(QStringLiteral("idle")); });
    g->helloTimer->start(opts.timing.helloTimeoutMs);
    return true;
  }

  // §4: past the pool's cap the guest link holding the most closes `bodyTooLarge`, this one on a tie.
  QString PairHost::hold(Guest* g, qint64 delta) {
    g->held += delta;
    pool += delta;
    if (delta <= 0 || pool <= g->opts.caps.maxGuestBytes) return QString();
    Guest* most = g;
    for (Guest* o : guestList)
      if (!o->opts.own && o->held > most->held) most = o;
    if (most == g) return QStringLiteral("bodyTooLarge");
    most->ep->close(QStringLiteral("bodyTooLarge"));   // drops `most`, its bytes leaving the pool
    return QString();
  }

  // The endpoint's own close: the guest leaves the list, its endpoint and link go after the call.
  void PairHost::drop(Guest* g, const QString& code) {
    if (!guestList.removeOne(g)) return;
    pool -= std::exchange(g->held, 0);
    chatWaiting.remove(g->id);
    g->helloTimer->stop();
    if (g->welcomed) emit left(viewOf(g), code);
    if (PairLink* link = g->ep->getLink()) link->deleteLater();
    g->ep->deleteLater();
  }

  void PairHost::onMessage(Guest* g, const PairMessage& m) {
    if (m.type == FrameType::HELLO) return hello(g, m.json);
    if (!g->welcomed) return g->ep->close(QStringLiteral("beforeHello"));
    if (m.type == FrameType::CANCEL) {
      if (g->ep->isQueued(m.stream)) g->cancelled.insert(m.stream);
      return;
    }
    if (m.type != FrameType::REQUEST) return;
    // An answer holds its stream until its last frame has left: a guest outrunning the link is cut off.
    if (g->ep->queuedResponses() >= g->opts.caps.maxStreams) return g->ep->close(QStringLiteral("tooManyStreams"));
    const PairRequest req{m.head.value("method").toString(), m.head.value("path").toString(),
                          m.head.value("query").toString(), m.head.value("headers").toObject(), m.body};
    if (!store) return g->ep->close(QStringLiteral("leaving"));
    const PairChatHook hook = chatHook(g);
    // A request whose body was dropped is answered as the viewer's it was: made an editor since, it would store nothing.
    const PairRemoved removed = [this, g](const QString& id, const QString& kind) {
      QJsonObject project;
      QJsonValue layout;
      store->get(id, project, layout);
      emit fileRemoved(viewOf(g), id, kind, project.value("name").toString());
    };
    const PairResponse res = respond(*store, g->tokens, req, !g->opts.own, m.bodiless || g->access == QLatin1String("view"), &hook, removed);
    // A cancel heard before the last frame leaves ends the stream with one empty FIN frame instead.
    const quint32 stream = m.stream;
    g->ep->sendBody(FrameType::RESPONSE, stream, QJsonObject{{"status", res.status}, {"headers", res.headers}}, res.body,
                    [g, stream] { return g->cancelled.contains(stream); }, [g, stream] { g->cancelled.remove(stream); });
  }

  void PairHost::hello(Guest* g, const QJsonObject& hello) {
    if (g->welcomed) return g->ep->close(QStringLiteral("badStream"));
    const QJsonValue v = hello.value("v");
    if (!v.isDouble() || v.toDouble() != config().protocolVersion) return g->ep->close(QStringLiteral("versionMismatch"));
    g->name = cleanPeerName(hello.value("name").toString());
    if (g->opts.secret.isEmpty()) return g->opts.own ? welcome(g) : g->ep->close(QStringLiteral("refused"));
    if (!sameSecret(hello.value("secret").toString(), g->opts.secret)) return g->ep->close(QStringLiteral("badSecret"));
    welcome(g);
  }

  void PairHost::welcome(Guest* g) {
    int others = 0;
    for (const Guest* o : guestList) others += o->welcomed && !o->opts.own;
    if (!g->opts.own && others >= config().caps.maxGuests) return g->ep->close(QStringLiteral("tooManyGuests"));
    g->helloTimer->stop();
    g->welcomed = true;
    const QString chosen = g->opts.access ? g->opts.access() : QString();
    g->access = g->opts.own ? QStringLiteral("edit") : isAccess(chosen) ? chosen : newGuestAccess();
    const GuestView view = viewOf(g);
    QPointer<PairEndpoint> ep(g->ep);
    g->ep->sendJson(FrameType::WELCOME, 0,
                    QJsonObject{{"v", config().protocolVersion}, {"name", name}, {"linkId", linkId}, {"access", g->access}});
    // A send that fails at once drops the guest inside the call.
    if (lead && !g->opts.own && ep && find(ep)) send(g, focusMessage(*lead));
    if (chat && !g->opts.own && ep && find(ep)) sendChat(g);
    if (ep && find(ep)) emit joined(view);
  }

  void PairHost::send(Guest* g, const QJsonObject& msg) {
    const quint32 stream = g->nextEvent;
    g->nextEvent += 2;
    g->ep->sendJson(FrameType::EVENT, stream, msg);
  }

  void PairHost::broadcast(const QJsonObject& msg, bool own) {
    for (Guest* g : QList<Guest*>(guestList))
      if (g->welcomed && !g->ep->isClosed() && (own || !g->opts.own)) send(g, msg);
  }

  bool PairHost::setAccess(int id, const QString& access) {
    for (Guest* g : guestList) {
      if (g->id != id || g->opts.own || g->ep->isClosed() || !isAccess(access)) continue;
      if (g->access == access) return true;
      g->access = access;
      if (g->welcomed) send(g, QJsonObject{{"type", "access"}, {"access", access}});
      emit accessChanged(viewOf(g));
      return true;
    }
    return false;
  }

  bool PairHost::remove(int id, const QString& code) {
    for (Guest* g : guestList)
      if (g->id == id && !g->opts.own && !g->ep->isClosed()) {
        g->ep->close(code);   // drops `g` inside the call
        return true;
      }
    return false;
  }

  void PairHost::focus(const std::optional<PairFocus>& f) {
    lead = f;
    if (!lead) return;
    if (lead->projectId.isEmpty()) lead->name.clear();
    broadcast(focusMessage(*lead), false);
  }

  void PairHost::close(const QString& code) {
    if (store) disconnect(store, nullptr, this, nullptr);
    for (Guest* g : QList<Guest*>(guestList)) g->ep->close(code);
    for (Guest* g : QList<Guest*>(guestList)) drop(g, code);
    pruneChatImages(true);
  }

}  // namespace stencil::net::pair
