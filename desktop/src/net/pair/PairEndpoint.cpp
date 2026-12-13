#include "PairEndpoint.hpp"

#include <QTimer>
#include <algorithm>
#include <utility>

namespace stencil::net::pair {

  PairEndpoint::PairEndpoint(PairLink* link, Role role, const Caps& caps, const Timing& timing,
                             Hooks hooks, QObject* parent)
      : QObject(parent), link(link), rx(role, caps, hooks.awaiting, hooks.admitted, hooks.progress), timing(timing), h(std::move(hooks)) {
    rx.wanted = h.wanted;
    rx.hold = h.hold;
    rx.bodyCap = h.bodyCap;
    lastRx.start();
    lastTx.start();
    pinger = new QTimer(this);
    connect(pinger, &QTimer::timeout, this, &PairEndpoint::tick);
    drainRetry = new QTimer(this);
    drainRetry->setSingleShot(true);
    connect(drainRetry, &QTimer::timeout, this, &PairEndpoint::flush);
    connect(link, &PairLink::message, this, &PairEndpoint::receive);
    connect(link, &PairLink::linkClosed, this, &PairEndpoint::ended);
    connect(link, &PairLink::drained, this, &PairEndpoint::flush);
    if (link->isClosed()) {
      QTimer::singleShot(0, this, [this] { ended(this->link ? this->link->closeCode() : QStringLiteral("linkLost")); });
      return;
    }
    pinger->start(timing.pingIntervalMs);
  }

  PairEndpoint::~PairEndpoint() {
    if (link) link->disconnect(this);
  }

  void PairEndpoint::receive(const QByteArray& bytes) {
    if (closed) return;
    lastRx.restart();
    const Received r = rx.push(bytes);
    if (!r.error.isEmpty()) {
      close(r.error);
      return;
    }
    if (!r.done) return;
    switch (r.msg.type) {
      case FrameType::PING:   // one pong waits at most: a peer that stops reading queues nothing here (§4)
        if (!std::exchange(pongWaits, true)) queue(FrameType::PONG, 0, QByteArray(), {}, [this] { pongWaits = false; });
        return;
      case FrameType::PONG: return;
      case FrameType::BYE: {
        const QString said = r.msg.json.value("code").toString();
        const QString code = config().closeCodes.contains(said) ? said : QStringLiteral("leaving");
        if (link) link->close(code);
        ended(code);
        return;
      }
      default:
        if (h.onMessage) h.onMessage(r.msg);
    }
  }

  void PairEndpoint::tick() {
    // Idle by what it hears, or stalled: frames have waited and none has left for as long (§4).
    const bool stalled = !lanes.isEmpty() && lastTx.elapsed() > timing.idleTimeoutMs;
    if (stalled || lastRx.elapsed() > timing.idleTimeoutMs) {
      close(QStringLiteral("idle"));
      return;
    }
    if (!std::exchange(pingWaits, true)) queue(FrameType::PING, 0, QByteArray(), {}, [this] { pingWaits = false; });
  }

  bool PairEndpoint::queue(FrameType type, quint32 stream, const QByteArray& bytes, Cancelled cancelled, Sent sent,
                           const QByteArray& body) {
    if (closed || !link) return false;
    const bool laned = type == FrameType::REQUEST || type == FrameType::RESPONSE || type == FrameType::CANCEL;
    const quint32 key = laned ? stream : 0;
    if (lanes.isEmpty()) lastTx.restart();
    auto lane = std::find_if(lanes.begin(), lanes.end(), [key](const auto& l) { return l.first == key; });
    if (lane == lanes.end()) lane = lanes.insert(lanes.end(), {key, {}});
    lane->second.append(Outgoing{bytes, body, 0, type, stream, std::move(cancelled), std::move(sent)});
    if (type == FrameType::RESPONSE) queuedStreams.insert(stream);
    backlog += bytes.size() + body.size();
    if (h.backlogCap > 0 && backlog > h.backlogCap) {   // §4: a peer that reads too slowly is a stalled one
      close(QStringLiteral("idle"));
      return false;
    }
    flush();
    return !closed;
  }

  // Up to `per` bytes from `at` across the prefix and the body, copying only what the frame carries.
  QByteArray PairEndpoint::sliceOf(const Outgoing& m, qsizetype per) {
    if (m.at >= m.bytes.size()) return m.body.mid(m.at - m.bytes.size(), per);
    QByteArray out = m.bytes.mid(m.at, per);
    if (out.size() < per) out += m.body.left(per - out.size());
    return out;
  }

  // One frame of each waiting lane in turn. A message whose `cancelled()` says so ends its stream with one
  // empty FIN frame in place of the rest. Everything is put in order before the send: it may re-enter.
  void PairEndpoint::flush() {
    const qsizetype per = std::max<qsizetype>(1, link ? link->maxChunk() - HEADER_BYTES : 1);
    while (!lanes.isEmpty() && !closed && link) {
      if (link->bufferedAmount() > config().bufferedHighBytes) {
        if (!link->signalsDrain()) drainRetry->start(10);
        return;
      }
      auto lane = lanes.takeFirst();
      Outgoing& m = lane.second.first();
      const bool cut = m.cancelled && m.cancelled();
      const QByteArray chunk = cut ? QByteArray() : sliceOf(m, per);
      backlog -= cut ? m.bytes.size() + m.body.size() - m.at : chunk.size();
      m.at += chunk.size();
      const bool last = cut || m.at >= m.bytes.size() + m.body.size();
      const QByteArray frame = encodeFrame({m.type, m.stream, last, chunk});
      const Sent sent = last ? m.sent : Sent();
      if (last && m.type == FrameType::RESPONSE) queuedStreams.remove(m.stream);
      if (last) lane.second.removeFirst();
      if (!lane.second.isEmpty()) lanes.append(std::move(lane));
      if (!link->send(frame)) {
        close(QStringLiteral("linkLost"));
        return;
      }
      lastTx.restart();
      if (sent) sent();
    }
  }

  bool PairEndpoint::sendJson(FrameType type, quint32 stream, const QJsonObject& obj) {
    return queue(type, stream, jsonBytes(obj));
  }

  bool PairEndpoint::sendBody(FrameType type, quint32 stream, const QJsonObject& head, const QByteArray& body,
                              Cancelled cancelled, Sent sent) {
    return queue(type, stream, streamBody(jsonBytes(head)), std::move(cancelled), std::move(sent), body);
  }

  bool PairEndpoint::cancel(quint32 stream) {
    rx.forget(stream);
    return sendEmpty(FrameType::CANCEL, stream);
  }

  bool PairEndpoint::sendEmpty(FrameType type, quint32 stream) { return queue(type, stream, QByteArray()); }

  void PairEndpoint::close(const QString& code, const QString& message) {
    if (closed) return;
    if (link && !link->isClosed()) {
      QJsonObject bye{{"code", code}};
      if (!message.isEmpty()) bye.insert("message", message);
      const QList<QByteArray> frames = chunkMessage(FrameType::BYE, 0, jsonBytes(bye), link->maxChunk());
      if (frames.size() == 1) link->send(frames.first());
      link->close(code);
    }
    ended(code);
  }

  void PairEndpoint::ended(const QString& code) {
    if (closed) return;
    closed = true;
    pinger->stop();
    drainRetry->stop();
    lanes.clear();
    queuedStreams.clear();
    backlog = 0;
    if (link) link->disconnect(this);
    if (h.onClose) h.onClose(code);
  }

}  // namespace stencil::net::pair
