// The real provider transport (llm/client/QtLlmTransport) against a local socket: a reply cut off
// mid-body is no answer, never a short success, one past maxLlmReplyBytes() is aborted unread (declared
// or chunked), a redirect is never followed with the key, and a stopped or destroyed request answers once or never.
#include "QtLlmTransport.hpp"
#include "llmSettings.hpp"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QJsonObject>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>
#include <cstdio>
#include <functional>
#include <memory>

#include "../../support/check.hpp"
#include "../../support/pump.hpp"

namespace {
  struct Got {
    bool done = false;
    int status = -1;
    QByteArray body;
    QString error;
  };

  // Answers every request with `head` and `body`, then closes the socket or keeps it open.
  Got postTo(const QByteArray& head, const QByteArray& body, bool close) {
    QTcpServer server;
    server.listen(QHostAddress::LocalHost, 0);
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
      QTcpSocket* s = server.nextPendingConnection();
      QObject::connect(s, &QTcpSocket::readyRead, s, [s, head, body, close] {
        s->readAll();
        s->write(head + "\r\n" + body);
        s->flush();
        if (close) s->disconnectFromHost();
      });
    });
    stencil::llm::QtLlmTransport transport;
    Got got;
    transport.postJson(QUrl(QStringLiteral("http://127.0.0.1:%1/v1/chat").arg(server.serverPort())), {}, "{}",
                       [&](int status, QByteArray b, QString err) {
                         got = {true, status, b, err};
                       });
    QDeadlineTimer cap(15000);
    while (!got.done && !cap.hasExpired()) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    return got;
  }

  // A local server that hands each request's socket to `answer`, and counts the requests.
  struct Stub {
    QTcpServer server;
    int requests = 0;
    QByteArray lastRequest;
    explicit Stub(std::function<void(QTcpSocket*)> answer) {
      server.listen(QHostAddress::LocalHost, 0);
      QObject::connect(&server, &QTcpServer::newConnection, &server, [this, answer] {
        QTcpSocket* s = server.nextPendingConnection();
        QObject::connect(s, &QTcpSocket::readyRead, s, [this, s, answer] {
          lastRequest = s->readAll();
          ++requests;
          answer(s);
        });
      });
    }
    QUrl url() const { return QUrl(QStringLiteral("http://127.0.0.1:%1/v1/chat").arg(server.serverPort())); }
  };

  const stencil::test::Pump pumpUntil{15000, stencil::test::PACE_20MS};

  void checkRedirectAndStops() {
    Stub second([](QTcpSocket* s) { s->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}"); s->disconnectFromHost(); });
    const QByteArray to = second.url().toString().toLatin1();
    Stub first([to](QTcpSocket* s) {
      s->write("HTTP/1.1 302 Found\r\nLocation: " + to + "\r\nContent-Length: 0\r\n\r\n");
      s->disconnectFromHost();
    });
    stencil::llm::QtLlmTransport transport;
    Got got;
    const auto keep = [&got](int status, QByteArray b, QString err) { got = {true, status, b, err}; };
    transport.postJson(first.url(), {{"Authorization", "Bearer provider-key"}}, "{}", keep);
    pumpUntil([&] { return got.done; });
    check(first.lastRequest.contains("Bearer provider-key"), "the key reaches the provider asked");
    check(got.done && got.status == 302 && second.requests == 0, "a 302 surfaces as its status; the key never reaches the second host");
    got = {};
    transport.getJson(first.url(), {{"Authorization", "Bearer provider-key"}}, keep);
    pumpUntil([&] { return got.done; });
    check(got.status == 302 && second.requests == 0, "…and a probe's GET follows no redirect either");

    Stub held([](QTcpSocket*) {});
    got = {};
    transport.postJson(held.url(), {}, "{}", keep);
    pumpUntil([&] { return held.requests == 1; });
    transport.abortActive();
    pumpUntil([&] { return got.done; });
    check(got.done && got.status == 0 && got.body.isEmpty(), "a stopped chat answers once, as no answer");

    int answers = 0;
    auto doomed = std::make_unique<stencil::llm::QtLlmTransport>();
    doomed->postJson(held.url(), {}, "{}", [&answers](int, QByteArray, QString) { ++answers; });
    pumpUntil([&] { return held.requests == 2; });
    doomed.reset();
    pumpUntil([] { return false; }, 200);
    check(answers == 0, "a transport destroyed mid-request never answers");

    const qint64 cap = stencil::llm::maxLlmReplyBytes();
    Stub chunked([cap](QTcpSocket* s) {
      s->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nTransfer-Encoding: chunked\r\n\r\n");
      const QByteArray piece = "100000\r\n" + QByteArray(1 << 20, 'x') + "\r\n";
      for (qint64 sent = 0; sent <= cap + (2 << 20); sent += 1 << 20) s->write(piece);
      s->write("0\r\n\r\n");
    });
    got = {};
    transport.postJson(chunked.url(), {}, "{}", keep);
    pumpUntil([&] { return got.done; }, 60000);
    check(got.done && got.status == 0 && got.body.isEmpty() && got.error.contains(QLatin1String("MiB")),
          "a chunked reply with no length is aborted once it passes the cap");
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  const Got whole = postTo("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 7\r\n", "{\"a\":1}", true);
  check(whole.done && whole.status == 200 && whole.body == "{\"a\":1}" && whole.error.isEmpty(), "a whole reply arrives as sent");

  const Got cut = postTo("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 100\r\n", "{\"a\":", true);
  check(cut.done && cut.status == 0 && cut.body.isEmpty() && !cut.error.isEmpty(),
        "a reply cut off mid-body is no answer, never a short 200");

  const qint64 cap = stencil::llm::maxLlmReplyBytes();
  const QJsonObject canon = stencil::llm::providersCanon();
  const qint64 clip = canon.value("replyImages").toObject().value("maxClipBytes").toInteger();
  check(clip > 0 && cap == canon.value("reply").toObject().value("maxBytes").toInteger() + 4 * ((clip + 2) / 3),
        "the reply cap is reply.maxBytes plus one maxClipBytes clip as base64 (§6.6)");
  const Got huge = postTo(QByteArray("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: ") +
                              QByteArray::number(cap + 1024 * 1024) + "\r\n",
                          QByteArray(64 * 1024, 'x'), true);
  check(huge.done && huge.status == 0 && huge.body.isEmpty() && huge.error.contains(QLatin1String("MiB")),
        "a reply past the cap is aborted, unread");

  const Got refused = postTo("HTTP/1.1 429 Too Many Requests\r\nContent-Length: 2\r\n", "{}", true);
  check(refused.done && refused.status == 429 && refused.body == "{}", "a provider's own error status still comes through");

  checkRedirectAndStops();
  std::printf("%s (%d failure(s))\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
