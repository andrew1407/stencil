// Headless check for the live push feed (net/liveFeed), driving a real LiveFeed against
// a mock QTcpServer that speaks the server's NDJSON project-events protocol: the hello
// frame, projectUpdated filtering, frame reassembly across two TCP writes, the "deleted"
// flag, that an https base is declined, and a dropped feed's one paced redial. Built only when Qt is present.
#include "LiveFeed.hpp"
#include "ServerClient.hpp"
#include "fetchGuard.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>
#include <functional>
#include <vector>

using namespace stencil::net;

#include "../support/check.hpp"
#include "../support/pump.hpp"

// Pump the event loop until pred() holds or a watchdog elapses (keeps the test from hanging).
const stencil::test::Pump pumpUntil{3000, stencil::test::PACE_20MS};

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  QTcpServer server;
  check(server.listen(QHostAddress::LocalHost, 0), "mock server listens");
  const quint16 editPort = server.serverPort();
  // LiveFeed dials (base REST port + 1), so the base's port is the edit port minus one.
  const QString base = QStringLiteral("http://127.0.0.1:%1").arg(editPort - 1);

  QByteArray helloSeen;
  bool pushed = false;
  QTcpSocket* peer = nullptr;
  QObject::connect(&server, &QTcpServer::newConnection, [&] {
    peer = server.nextPendingConnection();
    QObject::connect(peer, &QTcpSocket::readyRead, [&] {
      helloSeen += peer->readAll();
      if (pushed || !helloSeen.contains('\n')) return;  // wait for the hello line
      pushed = true;
      peer->write("{\"type\":\"welcome\",\"version\":1}\n");  // ignored (not a project-event)
      peer->write(
          "{\"type\":\"project-event\",\"event\":\"updated\","
          "\"project\":{\"id\":\"p1\",\"version\":5}}\n");
      // A frame split across two writes must reassemble from the buffer.
      peer->write("{\"type\":\"project-event\",\"event\":\"updated\",\"proj");
      peer->flush();
      peer->write("ect\":{\"id\":\"p1\",\"version\":7}}\n");
      peer->write("not json at all\n");  // ignored (unparseable)
      peer->write(
          "{\"type\":\"project-event\",\"event\":\"deleted\","
          "\"project\":{\"id\":\"p1\",\"version\":8}}\n");
      peer->flush();
    });
  });

  struct Evt {
    QString id;
    qint64 version;
    bool deleted;
  };
  std::vector<Evt> got;
  std::vector<bool> liveSeen;
  LiveFeed feed;
  QObject::connect(&feed, &LiveFeed::liveChanged, [&](bool on) { liveSeen.push_back(on); });
  QObject::connect(&feed, &LiveFeed::projectUpdated, [&](const QString& id, qint64 v, bool d) {
    got.push_back({id, v, d});
  });

  // An https origin can't speak the plaintext feed — declined, no subscription left behind.
  check(feed.subscribe("https://example.com:8090", "tok") == false, "https base declined");
  check(feed.getBase().isEmpty(), "declined https leaves no subscription");

  check(feed.subscribe(base, "tok-123"), "subscribe to an http base");
  check(feed.getBase() == base, "getBase() reflects the subscription");
  pumpUntil([&] { return got.size() >= 3; });

  check(got.size() == 3, "three project-events delivered (welcome + garbage ignored)");
  if (got.size() >= 3) {
    check(got[0].id == "p1" && got[0].version == 5 && !got[0].deleted, "updated v5 parsed");
    check(got[1].id == "p1" && got[1].version == 7 && !got[1].deleted, "split frame reassembled (v7)");
    check(got[2].id == "p1" && got[2].version == 8 && got[2].deleted, "deleted event flagged");
  }

  // The hello frame opens the GLOBAL feed: type=hello, empty projectId, a non-empty token.
  {
    const int nl = helloSeen.indexOf('\n');
    check(nl >= 0, "server received a hello line");
    const QJsonObject h = QJsonDocument::fromJson(helloSeen.left(nl)).object();
    check(h.value("type").toString() == QLatin1String("hello"), "hello type");
    check(h.value("projectId").toString().isEmpty(), "hello projectId empty (global feed)");
    check(!h.value("token").toString().isEmpty(), "hello carries the token");
  }

  check(feed.isLive() && liveSeen == std::vector<bool>{true}, "live once its hello is sent");
  feed.unsubscribe();
  check(feed.getBase().isEmpty(), "unsubscribe clears the subscription");
  check(!feed.isLive() && liveSeen == std::vector<bool>({true, false}), "…and no longer live after it");

  // A refused hello (an error frame, then the close) is not live, so the poll goes back to full speed.
  {
    QTcpServer refusing;
    check(refusing.listen(QHostAddress::LocalHost, 0), "a refusing server listens");
    QObject::connect(&refusing, &QTcpServer::newConnection, [&] {
      QTcpSocket* s = refusing.nextPendingConnection();
      QObject::connect(s, &QTcpSocket::readyRead, [s] {
        s->readAll();
        s->write("{\"type\":\"error\",\"code\":\"unauthorized\",\"message\":\"bad token\"}\n");
        s->flush();
      });
    });
    LiveFeed refused;
    std::vector<bool> seen;
    QObject::connect(&refused, &LiveFeed::liveChanged, [&](bool on) { seen.push_back(on); });
    refused.subscribe(QStringLiteral("http://127.0.0.1:%1").arg(refusing.serverPort() - 1), "bad");
    pumpUntil([&] { return seen.size() >= 2; });
    check(seen == std::vector<bool>({true, false}) && !refused.isLive(), "an error frame ends the live state");
    refused.unsubscribe();
  }

  // A line past the frame limit drops the feed even when its newline arrives with it.
  {
    QTcpServer hostile;
    check(hostile.listen(QHostAddress::LocalHost, 0), "a hostile server listens");
    QTcpSocket* bad = nullptr;
    bool sent = false;
    QObject::connect(&hostile, &QTcpServer::newConnection, [&] {
      bad = hostile.nextPendingConnection();
      QObject::connect(bad, &QTcpSocket::readyRead, [&] {
        bad->readAll();
        if (sent) return;
        sent = true;
        bad->write(QByteArray(stencil::net::fetchGuard::networkValue(QStringLiteral("feedFrameMaxBytes")) + 16, 'x') + '\n');
        bad->write("{\"type\":\"project-event\",\"event\":\"updated\",\"project\":{\"id\":\"p9\",\"version\":2}}\n");
        bad->flush();
      });
    });
    std::vector<QString> seen;
    LiveFeed flood;
    QObject::connect(&flood, &LiveFeed::projectUpdated, [&seen](const QString& id) { seen.push_back(id); });
    check(flood.subscribe(QStringLiteral("http://127.0.0.1:%1").arg(hostile.serverPort() - 1), "tok"),
          "subscribe to the hostile server");
    pumpUntil([&] { return sent && bad && bad->state() != QAbstractSocket::ConnectedState; }, 4000);
    pumpUntil([] { return false; }, 200);
    check(sent && seen.empty(), "an oversized line drops the feed before any frame after it");
    flood.unsubscribe();
  }

  // A dropped feed dials again once, after a pause rather than at once, and not at all once unsubscribed.
  {
    QTcpServer dropping;
    check(dropping.listen(QHostAddress::LocalHost, 0), "a dropping server listens");
    std::vector<qint64> dials;
    QElapsedTimer clock;
    clock.start();
    QObject::connect(&dropping, &QTcpServer::newConnection, [&] {
      QTcpSocket* s = dropping.nextPendingConnection();
      dials.push_back(clock.elapsed());
      QObject::connect(s, &QTcpSocket::readyRead, [s] { s->readAll(); s->disconnectFromHost(); });
    });
    LiveFeed feed2;
    feed2.subscribe(QStringLiteral("http://127.0.0.1:%1").arg(dropping.serverPort() - 1), "tok");
    pumpUntil([&] { return dials.size() >= 2; }, 6000);
    check(dials.size() == 2 && dials[1] - dials[0] >= 2500, "a drop dials again once, after its pause");
    const size_t dialled = dials.size();
    feed2.unsubscribe();
    pumpUntil([] { return false; }, 3500);
    check(dials.size() == dialled, "…and an unsubscribed feed never dials again");
  }

  // ── #1 connection-security policy (ServerClient::normalizeBase / isInsecureRemote) ──
  {
    typedef ServerClient SC;
    // Secure by default: a bare REMOTE host gets https; loopback keeps plaintext http.
    check(SC::normalizeBase("example.com:8090") == "https://example.com:8090", "bare remote -> https");
    check(SC::normalizeBase("localhost:8090") == "http://localhost:8090", "bare localhost -> http");
    check(SC::normalizeBase("127.0.0.1:8090") == "http://127.0.0.1:8090", "bare 127.0.0.1 -> http");
    // An explicit scheme is preserved (the user opts into cleartext deliberately).
    check(SC::normalizeBase("http://example.com:8090") == "http://example.com:8090", "explicit http preserved");
    check(SC::normalizeBase("https://example.com:8090/x/") == "https://example.com:8090", "https + path trimmed");
    // isInsecureRemote: only cleartext-to-a-remote-host trips it.
    check(SC::isInsecureRemote("http://example.com:8090"), "http remote flagged insecure");
    check(!SC::isInsecureRemote("http://localhost:8090"), "http loopback not flagged");
    check(!SC::isInsecureRemote("http://127.0.0.1:8090"), "http 127.0.0.1 not flagged");
    check(!SC::isInsecureRemote("https://example.com:8090"), "https remote is secure");
    check(SC::isLoopbackHost("::1"), "ipv6 ::1 is loopback");
  }

  std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
