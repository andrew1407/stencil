// The real provider transport (llm/client/QtLlmTransport) against a local socket: a reply cut off
// mid-body is no answer, never a short success, and one past maxLlmReplyBytes() is aborted unread.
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

#include "../../support/check.hpp"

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
  check(cap == 40 * 1024 * 1024, "40 MiB with today's numbers");
  const Got huge = postTo(QByteArray("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: ") +
                              QByteArray::number(cap + 1024 * 1024) + "\r\n",
                          QByteArray(64 * 1024, 'x'), true);
  check(huge.done && huge.status == 0 && huge.body.isEmpty() && huge.error.contains(QLatin1String("MiB")),
        "a reply past the cap is aborted, unread");

  const Got refused = postTo("HTTP/1.1 429 Too Many Requests\r\nContent-Length: 2\r\n", "{}", true);
  check(refused.done && refused.status == 429 && refused.body == "{}", "a provider's own error status still comes through");

  std::printf("%s (%d failure(s))\n", failures ? "FAILED" : "OK", failures);
  return failures ? 1 : 0;
}
