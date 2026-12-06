#include "QtLlmTransport.hpp"

#include "llmSettings.hpp"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <memory>

namespace stencil::llm {

  namespace {
    // Qt's default policy follows redirects while re-applying raw headers, which would hand
    // the API key to a second host. Refuse: a 30x surfaces as its own status instead.
    void applyNoRedirect(QNetworkRequest& req) {
      req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                       QVariant::fromValue(QNetworkRequest::ManualRedirectPolicy));
    }
  }

  // §6.6: reply.maxBytes plus one maxClipBytes clip as base64, 4 × ⌈maxClipBytes / 3⌉.
  qint64 maxLlmReplyBytes() {
    static const qint64 v = [] {
      const QJsonObject canon = providersCanon();
      const qint64 text = canon.value(QStringLiteral("reply")).toObject().value(QStringLiteral("maxBytes")).toInteger();
      const qint64 clip =
          canon.value(QStringLiteral("replyImages")).toObject().value(QStringLiteral("maxClipBytes")).toInteger();
      return text + 4 * ((clip + 2) / 3);
    }();
    return v;
  }

  QtLlmTransport::QtLlmTransport(QObject* parent)
      : QObject(parent), nam(new QNetworkAccessManager(this)) {}

  QtLlmTransport::~QtLlmTransport() = default;

  void QtLlmTransport::dispatch(
      QNetworkReply* reply,
      std::function<void(int status, QByteArray body, QString error)> cb) {
    // Context object is nam (owned by this transport): if the transport dies the connection is
    // severed and the lambda never runs on a dangling reply - as in ServerClient::requestAsync.
    auto over = std::make_shared<bool>(false);
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply, over](qint64 got, qint64 total) {
      if (got > maxLlmReplyBytes() || total > maxLlmReplyBytes()) { *over = true; reply->abort(); }
    });
    QObject::connect(reply, &QNetworkReply::finished, nam,
                     [reply, over, cb = std::move(cb)]() {
                       // Qt's transport errors sit below 100: a reply cut short or aborted is no answer
                       // whatever status line came first (net/RequestTransport.cpp replyStatus).
                       const QNetworkReply::NetworkError e = reply->error();
                       const bool cut = *over || (e != QNetworkReply::NoError && e < 100);
                       const int status = cut ? 0 : reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                       const QByteArray data = cut ? QByteArray() : reply->readAll();
                       QString err;
                       if (*over) err = QStringLiteral("the reply passed %1 MiB").arg(maxLlmReplyBytes() >> 20);
                       else if (e != QNetworkReply::NoError && status == 0) err = reply->errorString();
                       reply->deleteLater();
                       cb(status, data, err);
                     });
  }

  void QtLlmTransport::postJson(
      const QUrl& url, const QList<QPair<QByteArray, QByteArray>>& headers,
      const QByteArray& body,
      std::function<void(int status, QByteArray body, QString error)> cb) {
    QNetworkRequest req(url);
    // LLM chats are slow (a local vision model can chew for minutes): the canon
    // timeouts.chatSeconds (120 s), not serverClient's 20 s REST timeout.
    req.setTransferTimeout(llmChatTimeoutMs());
    applyNoRedirect(req);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    for (const auto& h : headers) req.setRawHeader(h.first, h.second);
    QNetworkReply* reply = nam->post(req, body);
    activePost = reply;  // abortActive() targets the latest chat POST
    dispatch(reply, std::move(cb));
  }

  void QtLlmTransport::abortActive() {
    if (activePost) activePost->abort();  // finished() fires with OperationCanceled
  }

  void QtLlmTransport::getJson(
      const QUrl& url, const QList<QPair<QByteArray, QByteArray>>& headers,
      std::function<void(int status, QByteArray body, QString error)> cb) {
    QNetworkRequest req(url);
    req.setTransferTimeout(llmProbeTimeoutMs());
    applyNoRedirect(req);
    for (const auto& h : headers) req.setRawHeader(h.first, h.second);
    dispatch(nam->get(req), std::move(cb));
  }

}  // namespace stencil::llm
