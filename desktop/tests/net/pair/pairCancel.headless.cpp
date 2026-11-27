// Slow links and given-up requests (contracts/pair/pair-contract.md §3–§4): a request times out only
// after silence, a late answer to a cancelled request is dropped with the link left up, and a host
// stops sending what was cancelled, a request held behind cancelled streams times out, and a link dying
// inside a request's send answers it from the event loop.
// Browser twin: browser/tests/net/pair/cancel.test.js.
#include "PairFrames.hpp"
#include "PairHost.hpp"
#include "PairTunnel.hpp"
#include "ServerClient.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPointer>
#include <QThread>
#include <QTimer>
#include <functional>
#include <limits>
#include <memory>
#include <QJsonArray>

#include "../../support/check.hpp"

using namespace stencil::net::pair;
using stencil::net::ServerClient;
using stencil::net::TransportReply;

namespace {

  const QString SECRET = QStringLiteral("AAECAwQFBgcICQoLDA0ODw");

  bool pumpUntil(const std::function<bool()>& ready, int ms = 4000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
      QThread::msleep(1);
    }
    return ready();
  }

  // One end of an in-memory link whose frames reach the other `delayMs` apart, in order.
  class DelayLink : public PairLink {
   public:
    DelayLink(int maxChunk, QObject* parent) : PairLink(maxChunk, QStringLiteral("loopback"), parent) {}
    bool send(const QByteArray& bytes) override {
      if (dieOnSend && !isClosed()) ended(QStringLiteral("linkLost"));   // its channel gone under the send
      if (isClosed() || !peer || bytes.size() > maxChunk()) return false;
      // Undelayed, a frame overtakes the slowed ones still on their way, as a restored send does.
      if (delayMs == 0) {
        QTimer::singleShot(0, this, [this, bytes] { if (peer && !isClosed()) peer->deliver(bytes); });
        return true;
      }
      queue << bytes;
      if (queue.size() == 1) next();
      return true;
    }
    void close(const QString& code) override {
      QPointer<DelayLink> to(peer);
      ended(code);
      if (to) QTimer::singleShot(0, to, [to, code] { if (to) to->ended(code); });
    }
    QPointer<DelayLink> peer;
    int delayMs = 0;
    bool dieOnSend = false;

   private:
    void next() {
      QTimer::singleShot(delayMs, this, [this] {
        if (queue.isEmpty()) return;
        const QByteArray bytes = queue.takeFirst();
        if (peer && !isClosed()) peer->deliver(bytes);
        if (!queue.isEmpty()) next();
      });
    }
    QList<QByteArray> queue;
  };

  PairHostStore* seededStore(QObject* parent) {
    auto* store = new PairHostStore({}, parent);
    store->share({QJsonObject{{"id", "p1"}, {"name", "Shared"}, {"updatedAt", 2000}}, QJsonObject{{"lines", QJsonArray()}}, {}});
    store->share({QJsonObject{{"id", "p2"}, {"name", "Other"}, {"updatedAt", 1500}}, QJsonValue::Null, {}});
    return store;
  }

  struct Pairing {
    QObject owner;
    PairHost* host = nullptr;
    PairTunnel* tunnel = nullptr;
    DelayLink* hostEnd = nullptr;
    std::unique_ptr<ServerClient> client;
  };

  // A host and a guest whose client has made its token; the host's frames then slow down.
  bool pairUp(Pairing& p, int maxChunk, int requestTimeoutMs) {
    Timing timing = config().timing;
    timing.requestTimeoutMs = requestTimeoutMs;
    p.host = new PairHost(seededStore(&p.owner), QStringLiteral("Host"), &p.owner);
    p.hostEnd = new DelayLink(maxChunk, nullptr);
    auto* guestEnd = new DelayLink(maxChunk, nullptr);
    p.hostEnd->peer = guestEnd;
    guestEnd->peer = p.hostEnd;
    PairHost::LinkOptions opts;
    opts.access = [] { return QStringLiteral("edit"); };   // an editor guest, as an edit invite makes it
    opts.secret = SECRET;
    opts.timing = timing;
    p.host->addLink(p.hostEnd, opts);
    p.tunnel = new PairTunnel(guestEnd, {QStringLiteral("Ann"), QStringLiteral("c1"), SECRET, timing}, &p.owner);
    bool open = false, connected = false;
    p.tunnel->open([&open](bool ok, const QString&) { open = ok; });
    if (!pumpUntil([&open] { return open; })) return false;
    p.client = std::make_unique<ServerClient>(p.tunnel->getAddress(), p.tunnel->transport());
    p.client->connectAsync(QString(), [&connected](bool ok) { connected = ok; });
    return pumpUntil([&connected] { return connected; });
  }

  QStringList listed(ServerClient& c, int ms = 4000) {
    QStringList ids;
    bool done = false;
    c.listProjectsAsync([&](bool ok, QVector<stencil::net::ServerProject> ps) {
      for (const auto& p : ps) ids << p.id;
      done = true;
      if (!ok) ids << QStringLiteral("!failed");
    });
    pumpUntil([&done] { return done; }, ms);
    return ids;
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  {
    Pairing p;
    check(pairUp(p, 40, 60), "a guest pairs over 40-byte frames");
    p.hostEnd->delayMs = 15;
    check(listed(*p.client) == QStringList{"p1", "p2"},
          "an answer that keeps arriving outlasts the request timeout: each frame well inside it, the whole far past it");
  }
  {
    Pairing p;
    check(pairUp(p, 40, 40), "a guest pairs for the timeout case");
    p.hostEnd->delayMs = 60;
    TransportReply reply;
    bool answered = false;
    p.tunnel->request({"GET", QUrl(p.tunnel->getAddress() + "/projects"), {}, {}, p.client->getToken(), {}},
                      [&](TransportReply r) { reply = r; answered = true; });
    check(pumpUntil([&answered] { return answered; }) && reply.status == 0 && reply.transportError.contains("timed out"),
          "a request whose answer goes silent past the timeout fails as a timeout");
    pumpUntil([] { return false; }, 400);
    check(!p.tunnel->isClosed(), "its late frames were dropped, not a badStream");
    p.hostEnd->delayMs = 0;
    const QStringList next = listed(*p.client);
    check(next == QStringList{"p1", "p2"} && p.tunnel->pendingCount() == 0, "the link carries the next request");
  }
  {
    Pairing p;
    check(pairUp(p, 40, 40), "a guest pairs for the held-request case");
    p.hostEnd->delayMs = 1000000;   // a host that never ends its cancelled streams
    const int cap = config().caps.maxStreams;
    int answered = 0, timedOut = 0;
    for (int i = 0; i <= cap; ++i)
      p.tunnel->request({"GET", QUrl(p.tunnel->getAddress() + "/projects"), {}, {}, p.client->getToken(), {}},
                        [&](TransportReply r) { ++answered; timedOut += r.transportError.contains("timed out"); });
    check(pumpUntil([&] { return answered == cap + 1; }, 2000) && timedOut == cap + 1,
          "a request held behind maxStreams cancelled streams times out too, never waiting for ever");
  }
  {
    Pairing p;
    check(pairUp(p, 40, 4000), "a guest pairs for the link dying inside a send");
    p.hostEnd->peer->dieOnSend = true;
    ServerClient* client = p.client.release();
    bool inside = true, fromLoop = false, deleted = false;
    client->listProjectsAsync([&](bool ok, QVector<stencil::net::ServerProject>) {
      fromLoop = !inside && !ok;
      delete client;   // as a session dropping the pairing's client inside its answer does
      deleted = true;
    });
    inside = false;
    check(pumpUntil([&deleted] { return deleted; }, 2000) && fromLoop,
          "a request whose link dies inside its send is answered from the event loop, its client deletable there");
    check(p.tunnel->isClosed() && p.tunnel->pendingCount() == 0, "and the tunnel holds nothing of it");
  }
  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
