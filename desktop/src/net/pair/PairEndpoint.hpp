#pragma once
// One side of a link speaking frames: messages out (a frame of each waiting lane in turn, held from when
// the link's buffer is over `rtc.bufferedHighBytes` until it drains to `rtc.bufferedLowBytes`), messages
// in (reassembled under the caps), pings, the idle close and the parting bye. Browser twin: browser/js/net/pair/endpoint.js.
#include "PairLink.hpp"
#include "PairReassembler.hpp"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <functional>

class QTimer;

namespace stencil::net::pair {

  class PairEndpoint : public QObject {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<bool(quint32 stream)> awaiting;
      // False while the peer may send only its hello (a host's unwelcomed guest).
      std::function<bool()> admitted;
      std::function<void(const PairMessage& msg)> onMessage;
      // Once, when the link has ended for any reason.
      std::function<void(const QString& code)> onClose;
      // Each frame of an awaited response (a guest's request timer hears it).
      std::function<void(quint32 stream)> progress;
      // §4: a host's `wanted` false drops that request's body unbuffered; `hold` is PairReassembler's; past
      // `backlogCap` bytes of queued, unsent messages (0: unbounded) the peer reads too slowly and closes `idle`.
      std::function<bool(const QJsonObject& head)> wanted = {};
      std::function<QString(qint64 delta, qint64 held)> hold = {};
      std::function<qint64(quint32 stream)> bodyCap = {};   // a guest's, PairReassembler's
      qint64 backlogCap = 0;
    };
    // Asked before each frame of a message: true ends its stream with one empty FIN frame instead.
    using Cancelled = std::function<bool()>;
    // Once the message's last frame (or the FIN that ended it) has left.
    using Sent = std::function<void()>;

    PairEndpoint(PairLink* link, Role role, const Caps& caps, const Timing& timing, Hooks hooks,
                 QObject* parent);
    ~PairEndpoint() override;

    bool isClosed() const { return closed; }
    PairLink* getLink() const { return link; }
    int droppingCount() const { return rx.droppingCount(); }
    // Response streams whose last frame has not yet left the outbox, and the bytes all queued messages still hold.
    int queuedResponses() const { return int(queuedStreams.size()); }
    qint64 backlogBytes() const { return backlog; }

    // False once the endpoint has closed; the frames otherwise leave in order.
    bool sendJson(FrameType type, quint32 stream, const QJsonObject& obj);
    bool sendBody(FrameType type, quint32 stream, const QJsonObject& head, const QByteArray& body,
                  Cancelled cancelled = {}, Sent sent = {});
    bool sendEmpty(FrameType type, quint32 stream);
    // A guest no longer wants `stream`'s answer: what arrives of it from here is dropped.
    bool cancel(quint32 stream);
    // A host's response stream whose last frame has not yet left.
    bool isQueued(quint32 stream) const { return queuedStreams.contains(stream); }

    // A best-effort bye straight onto the link, then the link's own close.
    void close(const QString& code = QStringLiteral("leaving"), const QString& message = QString());

   private:
    void receive(const QByteArray& bytes);
    void tick();
    bool queue(FrameType type, quint32 stream, const QByteArray& bytes, Cancelled cancelled = {}, Sent sent = {},
               const QByteArray& body = QByteArray());
    void flush();
    void ended(const QString& code);

    QPointer<PairLink> link;
    PairReassembler rx;
    Timing timing;
    Hooks h;
    QTimer* pinger;
    QTimer* drainRetry;
    QElapsedTimer lastRx;
    // One queued message, cut into frames as they leave: `bytes`, then `body` (a stream body's prefix and its
    // file, never joined into one copy).
    struct Outgoing {
      QByteArray bytes;
      QByteArray body;
      qsizetype at = 0;
      FrameType type = FrameType::NONE;
      quint32 stream = 0;
      Cancelled cancelled;
      Sent sent;
    };
    static QByteArray sliceOf(const Outgoing& m, qsizetype per);
    // §3: a `request`, `response` or `cancel` rides its stream's lane, every other type lane 0; the first
    // lane has the next turn.
    QList<QPair<quint32, QList<Outgoing>>> lanes;
    QElapsedTimer lastTx;   // since a frame last left, or the lanes last began to wait
    bool pingWaits = false;
    bool pongWaits = false;
    QSet<quint32> queuedStreams;
    qint64 backlog = 0;
    bool closed = false;
  };

}  // namespace stencil::net::pair
