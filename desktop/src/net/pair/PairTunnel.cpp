#include "PairTunnel.hpp"

#include <QCoreApplication>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>

namespace stencil::net::pair {

  namespace {
    // Statuses whose answer carries no body, as a fetch Response drops it.
    bool nullBody(int status) {
      return status == 101 || status == 103 || status == 204 || status == 205 || status == 304;
    }

    // §4: what a guest reads as raw bytes, a 2xx to a file's or a chat picture's GET; every other body it parses.
    bool readsJson(const TransportRequest& req, int status) {
      static const QRegularExpression raw(QStringLiteral("^/(projects/[^/]+/files|pair/chat/images)/[^/]+$"));
      return !(req.method == "GET" && status < 300 && raw.match(req.url.path(QUrl::FullyEncoded)).hasMatch());
    }

    // §4: a chat picture's answer holds at most caps.maxChatImageBytes, refused as it arrives, never buffered past it.
    qint64 bodyCapOf(const TransportRequest& req, const Caps& caps) {
      static const QRegularExpression picture(QStringLiteral("^/pair/chat/images/[^/]+$"));
      const bool asks = req.method == "GET" && picture.match(req.url.path(QUrl::FullyEncoded)).hasMatch();
      return asks ? caps.maxChatImageBytes : caps.maxBodyBytes;
    }

    class TunnelTransport : public RequestTransport {
     public:
      explicit TunnelTransport(PairTunnel* tunnel) : tunnel(tunnel), ctx(std::make_unique<QObject>()) {}

      void send(const TransportRequest& req, std::function<void(TransportReply)> done) override {
        QPointer<QObject> alive(ctx.get());
        auto guarded = [alive, done = std::move(done)](TransportReply r) { if (alive) done(std::move(r)); };
        if (tunnel) return tunnel->request(req, std::move(guarded));
        QTimer::singleShot(0, ctx.get(), [guarded] { guarded({0, {}, QStringLiteral("the pairing has ended")}); });
      }
      TransportFeed* feed() const override { return tunnel.data(); }

     private:
      QPointer<PairTunnel> tunnel;
      std::unique_ptr<QObject> ctx;
    };
  }  // namespace

  PairTunnel::PairTunnel(PairLink* link, const Options& opts, QObject* parent)
      : TransportFeed(parent), opts(opts) {
    link->setParent(this);
    helloTimer = new QTimer(this);
    helloTimer->setSingleShot(true);
    connect(helloTimer, &QTimer::timeout, this, [this] { close(QStringLiteral("idle")); });
    PairEndpoint::Hooks hooks;
    hooks.awaiting = [this](quint32 s) { return pending.contains(s); };
    hooks.onMessage = [this](const PairMessage& m) { onMessage(m); };
    hooks.onClose = [this](const QString& code) { onEnded(code); };
    hooks.progress = [this](quint32 s) {
      auto it = pending.find(s);
      if (it != pending.end() && it->timer->isActive()) it->timer->start(this->opts.timing.requestTimeoutMs);
      pump();   // a cancelled stream's FIN frees its place
    };
    hooks.bodyCap = [this](quint32 s) {
      const auto it = pending.constFind(s);
      return it == pending.constEnd() ? this->opts.caps.maxBodyBytes : bodyCapOf(it->req, this->opts.caps);
    };
    if (opts.own) hooks.hold = [](qint64, qint64) { return QString(); };
    ep = new PairEndpoint(link, Role::GUEST, opts.caps, opts.timing, std::move(hooks), this);
  }

  // Closed with its signals held: nothing re-enters a tunnel being destroyed.
  PairTunnel::~PairTunnel() {
    helloDone = nullptr;
    dying = true;
    blockSignals(true);
    ep->close(QStringLiteral("leaving"));
    if (!settled) settle(endCode);   // an end still waiting for the event loop
  }

  void PairTunnel::open(std::function<void(bool, const QString&)> done) {
    if (ep->isClosed() || helloDone || welcomed) {
      done(false, ep->isClosed() ? QStringLiteral("linkLost") : QStringLiteral("badStream"));
      return;
    }
    helloDone = std::move(done);
    helloTimer->start(opts.timing.helloTimeoutMs);
    QJsonObject hello{{"v", config().protocolVersion}, {"name", opts.name}, {"clientId", opts.clientId}};
    if (!opts.secret.isEmpty()) hello.insert("secret", opts.secret);
    ++sending;
    ep->sendJson(FrameType::HELLO, 0, hello);
    --sending;
  }

  void PairTunnel::onMessage(const PairMessage& m) {
    if (m.type == FrameType::WELCOME) {
      if (!helloDone || welcomed) return close(QStringLiteral("badStream"));
      const QJsonValue v = m.json.value("v");
      const QJsonValue linkId = m.json.value("linkId");
      if (!v.isDouble() || v.toDouble() != config().protocolVersion) return close(QStringLiteral("versionMismatch"));
      if (!linkId.isString() || !isLinkId(linkId.toString())) return close(QStringLiteral("badJson"));
      helloTimer->stop();
      welcomed = true;
      hostName = cleanPeerName(m.json.value("name").toString());
      address = pairAddress(linkId.toString());
      if (const QString a = m.json.value("access").toString(); isAccess(a)) access = a;
      emit liveChanged(true);
      std::exchange(helloDone, nullptr)(true, QString());
      return;
    }
    if (!welcomed) return close(QStringLiteral("beforeHello"));
    if (m.type == FrameType::RESPONSE) {
      const int status = m.head.value("status").toInt();
      const auto it = pending.constFind(m.stream);
      if (it != pending.constEnd() && readsJson(it->req, status) && jsonOverCaps(m.body, opts.caps))
        return finish(m.stream, {0, {}, QStringLiteral("the host sent a malformed answer")});
      return finish(m.stream, {status, nullBody(status) ? QByteArray() : m.body, QString()});
    }
    if (m.type != FrameType::EVENT) return;
    // A focus is never a project event: it leads the editor and never reaches the live feed.
    PairFocus f;
    if (m.json.value("type").toString() == QLatin1String("focus")) {
      if (focusOf(m.json, f)) emit focused(f.projectId, f.name);
      return;
    }
    std::optional<bool> on, ready;
    PairChatEntry entry;
    if (m.json.value("type").toString().startsWith(QLatin1String("chat"))) {
      if (!chatEventOf(m.json, on, ready, entry)) return;
      if (on) emit chatShared(*on);
      else if (ready) emit chatReady(*ready);
      else emit chatEntryArrived(entry);
      return;
    }
    if (m.json.value("type").toString() == QLatin1String("access")) {
      const QString a = m.json.value("access").toString();
      if (isAccess(a) && a != access) emit accessChanged(access = a);
      return;
    }
    onEvent(m.json);
  }

  // The live feed's own reading of a project event (net/LiveFeed.cpp parseFrames).
  void PairTunnel::onEvent(const QJsonObject& msg) {
    if (msg.value("type").toString() != QLatin1String("project-event")) return;
    const QJsonObject proj = msg.value("project").toObject();
    const QString id = proj.value("id").toString();
    if (id.isEmpty()) return;
    emit projectUpdated(id, proj.value("version").toInteger(),
                        msg.value("event").toString() == QLatin1String("deleted"));
  }

  void PairTunnel::close(const QString& code) { ep->close(code); }

  // A link that dies inside one of this tunnel's own sends ends from the event loop: its caller, and the
  // client above it, are still on the stack.
  void PairTunnel::onEnded(const QString& code) {
    endCode = code;
    if (sending && !dying) {
      QTimer::singleShot(0, this, [this, code] { if (!settled) settle(code); });
      return;
    }
    settle(code);
  }

  void PairTunnel::settle(const QString& code) {
    settled = true;
    helloTimer->stop();
    const bool wasLive = welcomed;
    welcomed = false;
    for (quint32 stream : pending.keys())
      finish(stream, {0, {}, QStringLiteral("the pairing ended (%1)").arg(code)});
    for (Held& held : std::exchange(waiting, {})) {
      held.timer->stop();
      held.timer->deleteLater();
      held.done({0, {}, QStringLiteral("the pairing ended (%1)").arg(code)});
    }
    if (wasLive) emit liveChanged(false);
    if (helloDone) std::exchange(helloDone, nullptr)(false, code);
    emit ended(code);
  }

  std::unique_ptr<RequestTransport> PairTunnel::transport() { return std::make_unique<TunnelTransport>(this); }

}  // namespace stencil::net::pair
