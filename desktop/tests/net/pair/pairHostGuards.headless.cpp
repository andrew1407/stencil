// The host's guards against its guests, over a link this suite drives by hand: a request before
// the welcome is refused before it is kept (beforeHello), a stalled link holds each answer's slot
// until tooManyStreams, a welcome whose send fails at once raises no join, a guest that leaves
// while its prompt is up is never let in, a link keeps its newest tokens only, a host's name is cleaned
// on the guest's side, the guests' shared byte pool and a slow reader's backlog. Browser twin: tunnel.test.js.
#include "PairFrames.hpp"
#include "PairHost.hpp"
#include "PairResponder.hpp"
#include "PairTunnel.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <limits>

#include "../../support/check.hpp"

using namespace stencil::net::pair;

namespace {

  // A link whose far end is this suite: frames it sends are kept, frames fed arrive at once.
  class HandLink : public PairLink {
   public:
    explicit HandLink(QObject* parent) : PairLink(65536, QStringLiteral("loopback"), parent) {}
    qint64 bufferedAmount() const override { return stalled ? std::numeric_limits<qint64>::max() : 0; }
    bool send(const QByteArray& bytes) override {
      if (isClosed() || refuseSends) return false;
      sent << bytes;
      return true;
    }
    void feed(const QByteArray& message, FrameType type, quint32 stream, bool fin = true) {
      const QList<QByteArray> frames = chunkMessage(type, stream, message, maxChunk());
      for (qsizetype i = 0; i < frames.size(); ++i)
        if (fin || i + 1 < frames.size()) deliver(frames[i]);
    }
    bool stalled = false;
    bool refuseSends = false;
    QList<QByteArray> sent;
  };

  QByteArray hello(const QString& secret = QString()) {
    QJsonObject h{{"v", config().protocolVersion}, {"name", "Guest"}, {"clientId", "c1"}};
    if (!secret.isEmpty()) h.insert("secret", secret);
    return jsonBytes(h);
  }

  QByteArray request() {
    return streamBody(jsonBytes(QJsonObject{{"method", "GET"}, {"path", "/projects"}, {"query", ""}, {"headers", QJsonObject()}}));
  }

  void settle() {
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  PairHostStore store({});
  PairHost host(&store, QStringLiteral("Host"), nullptr);

  // A request before the hello is refused at its first frame.
  int joined = 0;
  QObject::connect(&host, &PairHost::joined, &host, [&joined] { ++joined; });
  PairHost::LinkOptions secretOnly;
  secretOnly.secret = QStringLiteral("s");
  auto* early = new HandLink(nullptr);
  host.addLink(early, secretOnly);
  early->feed(request() + QByteArray(40000, 'x') + QByteArray(40000, 'y'), FrameType::REQUEST, 1, false);
  check(early->closeCode() == QLatin1String("beforeHello"), "a request before the hello closes with beforeHello");
  settle();
  check(host.linkCount() == 0, "the refused link leaves the host");

  // Only an invite's secret lets a guest in: a link with none is refused, whatever its hello says.
  auto* bare = new HandLink(nullptr);
  host.addLink(bare, PairHost::LinkOptions());
  bare->feed(hello(), FrameType::HELLO, 0);
  check(bare->closeCode() == QLatin1String("refused"), "a hello on a link with no invite secret is refused");
  settle();
  check(joined == 0 && host.guests().isEmpty() && host.linkCount() == 0, "and joins no one");

  // A welcome whose send fails at once drops the guest inside the call and raises no join.
  PairHost::LinkOptions invited;
  invited.secret = QStringLiteral("s");
  auto* broken = new HandLink(nullptr);
  QPointer<HandLink> brokenAlive(broken);
  host.addLink(broken, invited);
  broken->refuseSends = true;
  broken->feed(hello("s"), FrameType::HELLO, 0);
  settle();
  check(joined == 0 && (!brokenAlive || brokenAlive->isClosed()), "a welcome that cannot leave joins no one");

  // A stalled link keeps each answer's slot until its last frame leaves: maxStreams answers queue,
  // one more closes the link.
  auto* stall = new HandLink(nullptr);
  QPointer<HandLink> watch(stall);
  host.addLink(stall, invited);
  stall->feed(hello("s"), FrameType::HELLO, 0);
  check(joined == 1 && !stall->isClosed(), "the invited guest is welcomed");
  stall->stalled = true;
  const int cap = config().caps.maxStreams;
  for (int i = 0; i < cap; ++i) stall->feed(request(), FrameType::REQUEST, quint32(2 * i + 1));
  settle();
  check(watch && !stall->isClosed(), "maxStreams answers wait behind a stalled link");
  stall->feed(request(), FrameType::REQUEST, quint32(2 * cap + 1));
  check(watch && stall->closeCode() == QLatin1String("tooManyStreams"), "one more closes it with tooManyStreams");
  settle();
  check(host.linkCount() == 0, "the flooding guest leaves the host");

  // A cancel heard while the answer is stalled ends its stream with one empty FIN frame, nothing else.
  auto* quiet = new HandLink(nullptr);
  host.addLink(quiet, invited);
  quiet->feed(hello("s"), FrameType::HELLO, 0);
  quiet->stalled = true;
  const qsizetype before = quiet->sent.size();
  quiet->feed(request(), FrameType::REQUEST, 1);
  quiet->feed(QByteArray(), FrameType::CANCEL, 1);
  quiet->stalled = false;
  QElapsedTimer drained;
  drained.start();
  while (drained.elapsed() < 100) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
  QList<Frame> onStream;
  for (qsizetype i = before; i < quiet->sent.size(); ++i) {
    Frame f;
    QString error;
    if (decodeFrame(quiet->sent[i], config().caps, f, error) && f.stream == 1) onStream << f;
  }
  check(onStream.size() == 1 && onStream.first().fin && onStream.first().payload.isEmpty() &&
            onStream.first().type == FrameType::RESPONSE && !quiet->isClosed(),
        "a cancelled answer leaves as one empty FIN frame, the link up");

  // A link keeps its newest tokens only.
  QStringList tokens;
  for (int i = 0; i < config().tokenMaxPerLink + 2; ++i) respond(store, tokens, {"POST", "/auth/token", "", {}, "{}"});
  const QString oldest = tokens.first();
  respond(store, tokens, {"POST", "/auth/token", "", {}, "{}"});
  const PairResponse stale = respond(store, tokens, {"GET", "/projects", "", {{"authorization", "Bearer " + oldest}}, {}});
  check(tokens.size() == config().tokenMaxPerLink && stale.status == 401, "a newer mint retires the oldest token");

  // The guest cleans the host's name its welcome gives, as the host cleans the guest's.
  auto* toHost = new HandLink(nullptr);
  PairTunnel tunnel(toHost, {QStringLiteral("Guest"), QStringLiteral("c1"), QString()}, nullptr);
  tunnel.open([](bool, const QString&) {});
  toHost->feed(jsonBytes({{"v", config().protocolVersion}, {"name", QStringLiteral("Ho\u0007st<b>x</b>")}, {"linkId", "abcd1234"}}),
               FrameType::WELCOME, 0);
  check(tunnel.getHostName() == QLatin1String("Host<b>x</b>"), "control characters leave the host's name");

  // §4: every guest's unfinished requests share one pool; the byte past it closes the link holding the most.
  PairHost::LinkOptions pooled = invited;
  pooled.access = [] { return QStringLiteral("edit"); };
  pooled.caps.maxGuestBytes = 150000;
  const auto put = [](int n) {
    return streamBody(jsonBytes(QJsonObject{{"method", "PUT"}, {"path", "/projects/p1"}, {"query", ""}, {"headers", QJsonObject()}}),
                      QByteArray(n, 'a'));
  };
  auto* big = new HandLink(nullptr);
  auto* small = new HandLink(nullptr);
  host.addLink(big, pooled);
  host.addLink(small, pooled);
  big->feed(hello("s"), FrameType::HELLO, 0);
  small->feed(hello("s"), FrameType::HELLO, 0);
  big->feed(put(140000), FrameType::REQUEST, 1, false);
  check(!big->isClosed() && host.heldBytes() > 130000, "one guest's unfinished request holds its bytes in the pool");
  small->feed(put(70000), FrameType::REQUEST, 1, false);
  check(big->closeCode() == QLatin1String("bodyTooLarge") && !small->isClosed(),
        "past the pool the link holding the most closes bodyTooLarge, the arriving one stays");
  settle();
  check(host.heldBytes() > 0 && host.heldBytes() < 70000, "the closed link's bytes leave the pool");
  small->close(QStringLiteral("leaving"));
  settle();
  check(host.heldBytes() == 0, "and every closed link gives its bytes back");

  // §4: a guest that reads too slowly for what waits for it is closed as a stalled one is.
  PairHost::LinkOptions slow = invited;
  slow.caps.maxGuestBytes = 400;
  auto* lagging = new HandLink(nullptr);
  host.addLink(lagging, slow);
  lagging->feed(hello("s"), FrameType::HELLO, 0);
  lagging->stalled = true;
  for (int i = 0; i < 10 && !lagging->isClosed(); ++i) lagging->feed(request(), FrameType::REQUEST, quint32(2 * i + 1));
  check(lagging->closeCode() == QLatin1String("idle"), "answers waiting past maxGuestBytes close the link idle");
  settle();

  host.close();
  settle();
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
