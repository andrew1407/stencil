#include "PairLink.hpp"
#include "PairConfig.hpp"

namespace stencil::net::pair {

  PairLink::PairLink(int maxChunk, const QString& kind, QObject* parent)
      : QObject(parent), chunk(maxChunk), kindWord(kind) {}

  int PairLink::listenerCount() const {
    return receivers(SIGNAL(message(QByteArray))) + receivers(SIGNAL(linkClosed(QString)));
  }

  void PairLink::deliver(const QByteArray& bytes) {
    if (!closed) emit message(bytes);
  }

  void PairLink::ended(const QString& code) {
    if (closed) return;
    closed = true;
    this->code = code;
    emit linkClosed(code);
  }

  bool LoopbackLink::send(const QByteArray& bytes) {
    if (isClosed() || bytes.size() > maxChunk() || !peer) return false;
    queued += bytes.size();
    QPointer<LoopbackLink> self(this);
    QPointer<LoopbackLink> to(peer);
    QMetaObject::invokeMethod(peer, [self, to, bytes] {
      if (self) {
        const bool above = self->queued > config().bufferedLowBytes;
        self->queued -= bytes.size();
        if (above && self->queued <= config().bufferedLowBytes) emit self->drained();
      }
      if (to) to->deliver(bytes);
    }, Qt::QueuedConnection);
    return true;
  }

  // The peer ends after every message already sent to it has landed.
  void LoopbackLink::close(const QString& code) {
    QPointer<LoopbackLink> to(peer);
    ended(code);
    if (to) QMetaObject::invokeMethod(to, [to, code] { if (to) to->ended(code); }, Qt::QueuedConnection);
  }

  std::pair<LoopbackLink*, LoopbackLink*> loopbackPair(QObject* parent, int maxChunk, const QString& kind) {
    const int chunk = maxChunk > 0 ? maxChunk : config().chunkLoopback;
    auto* a = new LoopbackLink(chunk, parent, kind);
    auto* b = new LoopbackLink(chunk, parent, kind);
    a->setPeer(b);
    b->setPeer(a);
    return {a, b};
  }

}  // namespace stencil::net::pair
