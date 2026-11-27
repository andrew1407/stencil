// What a link does under load (contracts/pair §3–§4), over a link this suite drives by hand: a sender gives
// each waiting lane one frame in turn, a body the host does not want is dropped unbuffered, a guest's
// unfinished requests are bounded, one pong waits at most, a writer that stalls is closed, and a cap in
// characters counts code points. Browser twin: browser/tests/net/pair/wireFair.test.js.
#include "PairEndpoint.hpp"
#include "PairFrames.hpp"
#include "PairReassembler.hpp"
#include "PairResponder.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonObject>
#include <limits>

#include "../../support/check.hpp"

using namespace stencil::net::pair;

namespace {

  class HandLink : public PairLink {
   public:
    explicit HandLink(int maxChunk, QObject* parent) : PairLink(maxChunk, QStringLiteral("loopback"), parent) {}
    qint64 bufferedAmount() const override { return stalled ? std::numeric_limits<qint64>::max() : 0; }
    bool send(const QByteArray& bytes) override {
      if (isClosed()) return false;
      Frame f;
      QString error;
      if (decodeFrame(bytes, config().caps, f, error)) sent << f;
      return true;
    }
    void feed(FrameType type, quint32 stream, const QByteArray& message = QByteArray()) {
      for (const QByteArray& frame : chunkMessage(type, stream, message, 65536)) deliver(frame);
    }
    int count(FrameType type) const {
      return int(std::count_if(sent.begin(), sent.end(), [type](const Frame& f) { return f.type == type; }));
    }
    bool stalled = false;
    QList<Frame> sent;
  };

  void pump(int ms) {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
  }

  QByteArray put(int bodyBytes) {
    const QJsonObject head{{"method", "PUT"}, {"path", "/projects/p1"}, {"query", ""}, {"headers", QJsonObject()}};
    return streamBody(jsonBytes(head), QByteArray(bodyBytes, 'x'));
  }

  void lanesTakeTurns() {
    QObject owner;
    auto* link = new HandLink(64, &owner);
    PairEndpoint ep(link, Role::HOST, config().caps, config().timing, {}, &owner);
    link->stalled = true;   // everything queues first, then leaves in turn
    const QJsonObject ok{{"status", 200}, {"headers", QJsonObject()}};
    ep.sendBody(FrameType::RESPONSE, 1, ok, QByteArray(1000, 'x'));
    ep.sendJson(FrameType::EVENT, 2, QJsonObject{{"type", "a"}});
    ep.sendJson(FrameType::EVENT, 4, QJsonObject{{"type", "b"}});
    ep.sendBody(FrameType::RESPONSE, 3, QJsonObject{{"status", 204}, {"headers", QJsonObject()}}, QByteArray());
    link->stalled = false;
    pump(60);
    const auto first = [link](FrameType type, quint32 stream) {
      for (int i = 0; i < link->sent.size(); ++i)
        if (link->sent[i].type == type && link->sent[i].stream == stream) return i;
      return -1;
    };
    int parts = 0, fins = 0, longEnd = -1;
    for (int i = 0; i < link->sent.size(); ++i) {
      const Frame& f = link->sent[i];
      if (f.type != FrameType::RESPONSE || f.stream != 1) continue;
      ++parts;
      fins += f.fin;
      longEnd = i;
    }
    check(parts > 10 && fins == 1 && longEnd == link->sent.size() - 1 && link->sent[longEnd].fin,
          "the long answer leaves in order, its FIN last of all");
    check(first(FrameType::EVENT, 2) >= 0 && first(FrameType::EVENT, 2) < first(FrameType::EVENT, 4), "the shared lane keeps its order");
    check(first(FrameType::EVENT, 4) < longEnd && first(FrameType::RESPONSE, 3) >= 0 && first(FrameType::RESPONSE, 3) < longEnd,
          "an event and a short answer do not wait behind a long body");
  }

  void unwantedBodiesAndTheBound() {
    Caps caps = config().caps;
    const auto capAt = [](qint64 n) { return [n](qint64, qint64 held) { return held > n ? QStringLiteral("bodyTooLarge") : QString(); }; };
    PairReassembler viewer(Role::HOST, caps);
    viewer.wanted = [](const QJsonObject& head) { return viewerMay(head.value("method").toString(), head.value("path").toString()); };
    viewer.hold = capAt(1000);
    Received got;
    for (const QByteArray& f : chunkMessage(FrameType::REQUEST, 1, put(200000), 16384)) got = viewer.push(f);
    check(got.error.isEmpty() && got.done && got.msg.head.value("method").toString() == QLatin1String("PUT") && got.msg.body.isEmpty(),
          "a viewer's write ends with its head and none of its body: not even a 1000-byte bound was reached");

    PairReassembler bounded(Role::HOST, caps);
    bounded.hold = capAt(5000);
    const QList<QByteArray> a = chunkMessage(FrameType::REQUEST, 1, put(6000), 2048), b = chunkMessage(FrameType::REQUEST, 3, put(6000), 2048);
    QString error;
    for (const QByteArray& f : {a[0], b[0], a[1], b[1], a[2]})
      if (error.isEmpty()) error = bounded.push(f).error;
    check(error == QLatin1String("bodyTooLarge"), "one guest's unfinished requests hold at most the bound together");

    PairReassembler whole(Role::HOST, caps);
    whole.hold = capAt(5000);
    int done = 0;
    for (quint32 i = 0; i < 20; ++i)
      for (const QByteArray& f : chunkMessage(FrameType::REQUEST, 2 * i + 1, put(3000), 2048)) done += whole.push(f).done;
    check(done == 20, "a finished request gives its bytes back");
  }

  void aStalledWriterEnds() {
    QObject owner;
    Timing timing = config().timing;
    timing.pingIntervalMs = 20;
    timing.idleTimeoutMs = 120;
    auto* link = new HandLink(65536, &owner);
    QString closed;
    PairEndpoint ep(link, Role::HOST, config().caps, timing, {{}, {}, {}, [&closed](const QString& code) { closed = code; }, {}}, &owner);
    link->stalled = true;
    for (int i = 0; i < 30; ++i) link->feed(FrameType::PING, 0);
    ep.sendJson(FrameType::EVENT, 2, QJsonObject{{"type", "x"}});
    QElapsedTimer t;
    t.start();
    while (closed.isEmpty() && t.elapsed() < 2000) {
      link->feed(FrameType::PING, 0);   // it still talks, so it is never idle by what it sends
      pump(10);
    }
    check(closed == QLatin1String("idle") && t.elapsed() >= 100, "frames waiting with none leaving for idleTimeoutMs close the link idle");

    auto* drains = new HandLink(65536, &owner);
    PairEndpoint second(drains, Role::HOST, config().caps, config().timing, {}, &owner);
    drains->stalled = true;
    for (int i = 0; i < 20; ++i) drains->feed(FrameType::PING, 0);
    drains->stalled = false;
    pump(60);
    check(drains->count(FrameType::PONG) == 1, "twenty pings answered while the link drains leave exactly one pong");
  }

  void capsCountCodePoints() {
    const QString face = QString::fromUtf8("\xF0\x9F\x98\x80");   // U+1F600, two UTF-16 units
    check(charCount(QStringLiteral("a") + face + QStringLiteral("b")) == 3, "a pair counts as one character");
    check(cutChars(face.repeated(3), 2) == face.repeated(2), "a cut never leaves half a pair");
    check(cleanPeerName(face.repeated(config().caps.maxNameChars + 5)) == face.repeated(config().caps.maxNameChars),
          "a name is cut at caps.maxNameChars characters");
    check(trimAscii(QString::fromUtf8(" \t\xC2\xA0\r\n")) == QString::fromUtf8("\xC2\xA0"), "only ASCII white space is trimmed");
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  lanesTakeTurns();
  unwantedBodiesAndTheBound();
  aStalledWriterEnds();
  capsCountCodePoints();
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
