#pragma once
// How ServerClient's requests reach a server: one request in, one reply out on the GUI thread.
// The default body is QNAM over http(s); a pairing's tunnel (net/pair/PairTunnel) is the other,
// with the live feed it carries itself. Browser twin: ServerConnection's injected `fetchImpl`.
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;

namespace stencil::net {

  struct TransportRequest {
    QByteArray method;
    QUrl url;
    QByteArray body;
    QString contentType;
    QString bearer;
    QByteArray ifNoneMatch;
  };

  // A project route, each id a percent-encoded path segment (browser encodeURIComponent): `/projects/{id}[/files/{kind}]`.
  inline QString projectPath(const QString& id, const QString& kind = QString()) {
    const auto seg = [](const QString& s) { return QString::fromLatin1(QUrl::toPercentEncoding(s)); };
    return "/projects/" + seg(id) + (kind.isEmpty() ? QString() : "/files/" + seg(kind));
  }

  // `status` 0 = no answer (cut short, aborted, timed out); `transportError` then says why.
  struct TransportReply {
    int status = 0;
    QByteArray body;
    QString transportError;
  };

  // A feed of project events the transport carries itself, raised as LiveFeed raises them.
  class TransportFeed : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;
    virtual bool isLive() const = 0;

   signals:
    void projectUpdated(const QString& id, qint64 version, bool deleted);
    void liveChanged(bool live);
  };

  // `done` runs once, never after the transport is destroyed.
  class RequestTransport {
   public:
    virtual ~RequestTransport() = default;
    virtual void send(const TransportRequest& req, std::function<void(TransportReply)> done) = 0;
    // Null: the server's own events channel (LiveFeed) carries the feed.
    virtual TransportFeed* feed() const { return nullptr; }
  };

  class QnamTransport : public RequestTransport {
   public:
    QnamTransport();
    ~QnamTransport() override;
    void send(const TransportRequest& req, std::function<void(TransportReply)> done) override;

   private:
    QNetworkAccessManager* nam;
  };

}  // namespace stencil::net
