#include "RequestTransport.hpp"
#include "fetchGuard.hpp"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace stencil::net {

  namespace {
    // A reply past the fetch cap is aborted mid-body, as fetchGuard's own; it fails like any other.
    void capReply(QNetworkReply* reply) {
      QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64 total) {
        if (got > fetchGuard::MAX_FETCH_BYTES || total > fetchGuard::MAX_FETCH_BYTES) reply->abort();
      });
    }

    // Qt's transport errors sit below 100: a reply aborted (the cap, the transfer timeout) or cut
    // short is no answer, whatever status line came before it.
    int replyStatus(QNetworkReply* reply) {
      const QNetworkReply::NetworkError e = reply->error();
      if (e != QNetworkReply::NoError && e < 100) return 0;
      return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    }
  }  // namespace

  QnamTransport::QnamTransport() : nam(new QNetworkAccessManager) {}

  QnamTransport::~QnamTransport() { delete nam; }

  void QnamTransport::send(const TransportRequest& r, std::function<void(TransportReply)> done) {
    QNetworkRequest req{r.url};
    // Bounded so a hung/malicious server cannot wedge a transfer forever.
    req.setTransferTimeout(fetchGuard::fetchTimeoutMs());
    // Qt re-sends raw headers on a redirect, so the bearer would follow it; a 3xx is a failure.
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    if (!r.bearer.isEmpty())
      req.setRawHeader("Authorization", "Bearer " + r.bearer.toUtf8());
    if (!r.contentType.isEmpty())
      req.setHeader(QNetworkRequest::ContentTypeHeader, r.contentType);
    if (!r.ifNoneMatch.isEmpty()) req.setRawHeader("If-None-Match", r.ifNoneMatch);
    QNetworkReply* reply = nam->sendCustomRequest(req, r.method, r.body);
    capReply(reply);
    // Context object is nam (owned by this transport): when it dies the connection is severed and
    // this slot never runs on a dangling owner.
    QObject::connect(reply, &QNetworkReply::finished, nam, [reply, done = std::move(done)] {
      TransportReply out;
      out.status = replyStatus(reply);
      out.body = reply->readAll();
      out.transportError = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString();
      reply->deleteLater();
      done(std::move(out));
    });
  }

}  // namespace stencil::net
