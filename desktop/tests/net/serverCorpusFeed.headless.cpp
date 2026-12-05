// LiveFeed over common/fixtures/server/feed.json, against a QTcpServer playing the hub: its hello is a
// corpus hello (its own clientId aside), every corpus event is raised, and no notice is.
#include "LiveFeed.hpp"
#include "serverCorpus.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <functional>
#include <vector>

using stencil::net::LiveFeed;

namespace {
  void pumpUntil(const std::function<bool()>& pred, int timeoutMs = 3000) {
    QElapsedTimer t;
    t.start();
    while (!pred() && t.elapsed() < timeoutMs) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  }

  QByteArray line(const QJsonValue& frame) { return QJsonDocument(frame.toObject()).toJson(QJsonDocument::Compact) + '\n'; }
}  // namespace

void walkFeedCorpus() {
  const QJsonObject feed = readJsonFile(corpusPath("server/feed.json")).object();
  const QJsonArray events = feed.value("events").toArray();
  QTcpServer server;
  check(server.listen(QHostAddress::LocalHost, 0), "feed: the hub listens");
  QByteArray hello;
  QTcpSocket* peer = nullptr;
  QObject::connect(&server, &QTcpServer::newConnection, [&] {
    peer = server.nextPendingConnection();
    QObject::connect(peer, &QTcpSocket::readyRead, [&] {
      const bool first = !hello.contains('\n');
      hello += peer->readAll();
      if (!first || !hello.contains('\n')) return;
      for (const QJsonValue& e : events) peer->write(line(e.toObject().value("frame")));
      peer->flush();
    });
  });
  struct Evt {
    QString id;
    qint64 version;
    bool deleted;
  };
  std::vector<Evt> got;
  LiveFeed live;
  QObject::connect(&live, &LiveFeed::projectUpdated,
                   [&](const QString& id, qint64 v, bool d) { got.push_back({id, v, d}); });
  live.subscribe(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort() - 1), feed.value("token").toString());
  pumpUntil([&] { return got.size() >= size_t(events.size()); });

  QJsonObject sent = QJsonDocument::fromJson(hello.left(hello.indexOf('\n'))).object();
  check(!sent.value("clientId").toString().isEmpty(), "feed: the hello names a client");
  sent.insert("clientId", QStringLiteral("c_walker"));
  bool corpusHello = false;
  for (const QJsonValue& h : feed.value("hellos").toArray()) corpusHello |= h.toObject().value("frame").toObject() == sent;
  check(corpusHello, "feed: the hello is a corpus hello");

  bool same = got.size() == size_t(events.size());
  for (int i = 0; same && i < events.size(); ++i) {
    const QJsonObject f = events[i].toObject().value("frame").toObject();
    const QJsonObject p = f.value("project").toObject();
    same = got[i].id == p.value("id").toString() && got[i].version == qint64(p.value("version").toDouble()) &&
           got[i].deleted == (f.value("event").toString() == "deleted");
  }
  check(same, "feed: every corpus event is raised as sent");

  for (const QJsonValue& n : feed.value("notices").toArray()) peer->write(line(n.toObject().value("frame")));
  peer->flush();
  pumpUntil([] { return false; }, 300);
  check(got.size() == size_t(events.size()), "feed: no notice is taken for an event");
  live.unsubscribe();
}
