// PairTunnel's requests (contracts/pair/pair-contract.md §4): each carried as a request stream, at most
// caps.maxStreams open, the rest held in order, each timed out on silence. Browser twin: browser/js/net/pair/tunnel.js #fetch.
#include "PairTunnel.hpp"

#include <QCoreApplication>
#include <QTimer>

namespace stencil::net::pair {

  void PairTunnel::request(const TransportRequest& req, std::function<void(TransportReply)> done) {
    const QUrl origin = req.url.adjusted(QUrl::RemoveUserInfo | QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment);
    QString refusal;
    if (!welcomed || origin != QUrl(address)) refusal = QStringLiteral("no pairing reaches %1").arg(req.url.host());
    else if (ep->isClosed()) refusal = QStringLiteral("the pairing has ended");
    else if (req.body.size() > opts.caps.maxBodyBytes) refusal = QStringLiteral("request body over the pairing cap");
    if (!refusal.isEmpty()) {
      QObject* ctx = dying ? static_cast<QObject*>(QCoreApplication::instance()) : this;
      QTimer::singleShot(0, ctx, [done = std::move(done), refusal] { done({0, {}, refusal}); });
      return;
    }
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, timer] {
      for (qsizetype i = 0; i < waiting.size(); ++i) {
        if (waiting[i].timer != timer) continue;
        Held held = waiting.takeAt(i);
        timer->deleteLater();
        return held.done({0, {}, QStringLiteral("the pairing request timed out")});
      }
    });
    timer->start(opts.timing.requestTimeoutMs);
    waiting.append({req, std::move(done), timer});
    pump();
  }

  // A cancelled stream holds its place until the host's FIN ends it, so the host never counts one too many.
  void PairTunnel::pump() {
    while (!waiting.isEmpty() && !ep->isClosed() && pending.size() + ep->droppingCount() < opts.caps.maxStreams) {
      Held next = waiting.takeFirst();
      next.timer->stop();
      next.timer->deleteLater();
      send(next.req, std::move(next.done));
    }
  }

  void PairTunnel::send(const TransportRequest& req, std::function<void(TransportReply)> done) {
    QJsonObject headers;
    if (!req.bearer.isEmpty()) headers.insert("authorization", QStringLiteral("Bearer ") + req.bearer);
    if (!req.contentType.isEmpty()) headers.insert("content-type", req.contentType);
    if (!req.ifNoneMatch.isEmpty()) headers.insert("if-none-match", QString::fromUtf8(req.ifNoneMatch));
    const QJsonObject head{{"method", QString::fromLatin1(req.method)}, {"path", req.url.path(QUrl::FullyEncoded)},
                           {"query", req.url.query(QUrl::FullyEncoded)}, {"headers", headers}};
    const quint32 stream = nextStream;
    nextStream += 2;
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, stream] {
      if (!pending.contains(stream)) return;
      ep->cancel(stream);
      finish(stream, {0, {}, QStringLiteral("the pairing request timed out")});
    });
    pending.insert(stream, Pending{std::move(done), timer, {req.method, req.url, {}, {}, {}, {}}});
    // The timeout is silence: armed once the request has left, re-armed by each frame of its answer.
    const auto armed = [this, stream] {
      auto it = pending.find(stream);
      if (it != pending.end()) it->timer->start(opts.timing.requestTimeoutMs);
    };
    // A send refused at once still answers from the event loop, as every other reply does.
    ++sending;
    const bool queued = ep->sendBody(FrameType::REQUEST, stream, head, req.body, {}, armed);
    --sending;
    if (!queued)
      QTimer::singleShot(0, this, [this, stream] { finish(stream, {0, {}, QStringLiteral("the pairing has ended")}); });
  }

  void PairTunnel::finish(quint32 stream, TransportReply reply) {
    auto it = pending.find(stream);
    if (it == pending.end()) return;
    Pending p = std::move(*it);
    pending.erase(it);
    p.timer->stop();
    p.timer->deleteLater();
    pump();
    p.done(std::move(reply));
  }

}  // namespace stencil::net::pair
