// Headless check for the untrusted-fetch SSRF guard (net/fetchGuard) — the desktop port of
// cli/src/net.zig: the host spellings the shared corpus lacks, URLs, the DNS leg over a stub resolver
// (a name that does not resolve refused), the request the guard hands out carrying the house timeout and following no redirect,
// and get() against a loopback server: the body cap, the deadline, a context gone mid-request.
// The corpus itself is walked by hostsFixtures.headless.cpp.
#include "fetchGuard.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QStringList>
#include <QUrl>
#include <cstdio>
#include <iterator>
#include <memory>

#include "../support/check.hpp"

namespace guard = stencil::net::fetchGuard;

void checkHostsCorpus();   // hostsFixtures.headless.cpp

namespace {

  struct HostCase {
    const char* host;
    bool blockedLoose;  // strict=false (a URL the user named)
    bool blockedStrict;
    const char* why;
  };

  // Spellings fixtures/net/hosts.json lacks; hostsFixtures.headless.cpp walks the rest.
  const HostCase HOSTS[] = {
      {"febf::1", true, true, "the top of fe80::/10"},
      {"LOCALHOST", false, true, "the loopback name, case-insensitively"},
      {"cdn.example.org", false, false, "a public sub-domain"},
      {"12345.example.com", false, false, "a name that merely starts numeric"},
  };

  const HostCase ENCODINGS[] = {
      {"0xa9fea9fe", true, true, "169.254.169.254 as lower-case hex"},
      {"169.16689662", true, true, "…short-dotted (2 parts)"},
      {"167772161", true, true, "10.0.0.1 as decimal"},
      {"0x0A000001", true, true, "…as hex"},
      {"0300.0250.0.1", true, true, "192.168.0.1 with octal parts"},
      {"999999999999", false, false, "a value past u32 is not an IPv4 form"},
      {"1.2.3.4.5", false, false, "five parts is not an IPv4 form"},
      {"10.0.0.256", false, false, "an out-of-range octet is not an IPv4 form"},
      {"0x", false, false, "a bare 0x prefix is not a number"},
      {"09", false, false, "a bad octal digit is not a number"},
  };

  void runHostTable(const HostCase* cases, int n, const char* label) {
    std::printf("%s:\n", label);
    for (int i = 0; i < n; ++i) {
      const HostCase& c = cases[i];
      char msg[192];
      std::snprintf(msg, sizeof(msg), "%s (%s) — %s%s", c.host, c.why,
                    c.blockedLoose ? "blocked" : "allowed",
                    c.blockedStrict == c.blockedLoose ? " in both modes"
                                                      : ", blocked when strict");
      check(guard::isBlockedHost(QString::fromLatin1(c.host), false) == c.blockedLoose &&
                guard::isBlockedHost(QString::fromLatin1(c.host), true) == c.blockedStrict,
            msg);
    }
  }

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  runHostTable(HOSTS, int(std::size(HOSTS)), "host classes");
  runHostTable(ENCODINGS, int(std::size(ENCODINGS)), "alternate numeric encodings");

  std::printf("numeric vs name:\n");
  check(guard::isNumericHost("169.254.169.254") && guard::isNumericHost("::1") &&
            guard::isNumericHost("0xA9FEA9FE") && guard::isNumericHost("10.0"),
        "every IP form reads as numeric (so it needs no lookup)");
  check(!guard::isNumericHost("example.com") && !guard::isNumericHost("localhost") &&
            !guard::isNumericHost("12345.example.com"),
        "…and a DNS name does not");

  std::printf("URLs:\n");
  check(!guard::blockedReason(QUrl("http://169.254.169.254/latest/meta-data/"), false).isEmpty(),
        "a metadata URL is refused");
  check(!guard::blockedReason(QUrl("http://[::1]:9000/x"), true).isEmpty(),
        "a bracketed IPv6 loopback URL is refused when strict");
  check(!guard::blockedReason(QUrl("http://user:pass@10.0.0.1:8080/x"), false).isEmpty(),
        "userinfo and a port do not hide the host");
  check(!guard::blockedReason(QUrl("http:///only-path"), false).isEmpty(),
        "a URL with no host is refused");
  check(!guard::blockedReason(QUrl("file:///etc/passwd"), false).isEmpty(),
        "a file: URL is refused");
  check(guard::blockedReason(QUrl("https://example.com/a.png"), true).isEmpty(),
        "…while a normal public image URL is allowed, even when strict");
  check(guard::blockedReason(QUrl("http://127.0.0.1:8080/fixture.png"), false).isEmpty(),
        "…and the user's own localhost fixture server stays reachable");

  std::printf("scheme gate (the OS URL handler):\n");
  check(guard::isWebScheme(QUrl("http://example.com")) &&
            guard::isWebScheme(QUrl("https://example.com")) &&
            guard::isWebScheme(QUrl("HTTPS://example.com")),
        "http(s) may be opened");
  check(!guard::isWebScheme(QUrl("file:///etc/passwd")) &&
            !guard::isWebScheme(QUrl("smb://host/share")) &&
            !guard::isWebScheme(QUrl("javascript:alert(1)")) &&
            !guard::isWebScheme(QUrl("data:text/html,x")) &&
            !guard::isWebScheme(QUrl("ftp://host/x")),
        "…and nothing else is");

  std::printf("request shape:\n");
  const QNetworkRequest req = guard::request(QUrl("https://example.com/a.png"));
  QFile table(QStringLiteral(":/config/constants.json"));
  const int canon = table.open(QIODevice::ReadOnly)
      ? QJsonDocument::fromJson(table.readAll()).object().value("NETWORK").toObject()
            .value("fetchTimeoutMs").toInt()
      : -1;
  check(canon > 0 && guard::fetchTimeoutMs() == canon,
        "the timeout is constants.json NETWORK.fetchTimeoutMs, the browser's");
  check(guard::FETCH_TIMEOUT_FALLBACK_MS == canon, "…and the qrc-less fallback is the same value");
  check(req.transferTimeout() == guard::fetchTimeoutMs(), "the house transfer timeout is set");
  check(req.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt() ==
            int(QNetworkRequest::ManualRedirectPolicy),
        "…and redirects are refused: a public first hop cannot 30x-bounce inward");
  table.seek(0);
  const QJsonObject net = QJsonDocument::fromJson(table.readAll()).object().value("NETWORK").toObject();
  check(net.value("fetchBodyMaxBytes").toInteger() > 0 &&
            guard::maxFetchBytes() == net.value("fetchBodyMaxBytes").toInteger(),
        "the body cap is constants.json NETWORK.fetchBodyMaxBytes, every surface's");

  // The DNS leg, over the resolver seam: no real lookup, so it runs offline and never waits on a resolver.
  std::printf("resolution:\n");
  {
    QStringList asked;
    guard::setResolver([&asked](const QString& host) {
      asked << host;
      if (host == QLatin1String("loop.test")) return QList<QHostAddress>{QHostAddress::LocalHost};
      if (host == QLatin1String("intranet.test")) return QList<QHostAddress>{QHostAddress("93.184.216.34"), QHostAddress("10.0.0.7")};
      if (host == QLatin1String("public.test")) return QList<QHostAddress>{QHostAddress("93.184.216.34")};
      return QList<QHostAddress>{};
    });
    check(guard::resolvesToBlocked("loop.test", true), "a name resolving to loopback is refused when strict");
    check(!guard::resolvesToBlocked("loop.test", false), "…and allowed when not");
    check(guard::resolvesToBlocked("intranet.test", false), "one private address among public ones refuses the name");
    check(!guard::resolvesToBlocked("public.test", true), "a name resolving only to public addresses passes");
    check(guard::resolvesToBlocked("nothing.test", false), "a name that resolves to nothing is refused, not left to the fetch");
    const auto verdict = [&app](const char* url) {
      bool settled = false;
      QString why;
      guard::checkAsync(&app, QUrl(QString::fromLatin1(url)), false, [&](const QString& reason) {
        settled = true;
        why = reason;
      });
      for (int spins = 0; !settled && spins < 200; ++spins) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      return settled ? why : QStringLiteral("(never settled)");
    };
    check(verdict("http://nothing.test/a.png").contains(QLatin1String("does not resolve")),
          "…and so is a URL naming it, before any request");
    check(verdict("http://intranet.test/a.png").contains(QLatin1String("internal/blocked host")), "checkAsync refuses a private answer");
    check(verdict("http://public.test/a.png").isEmpty(), "…and passes a public one");
    asked.clear();
    check(verdict("http://10.0.0.7/a.png").contains(QLatin1String("internal/blocked host")) && asked.isEmpty(),
          "a literal is judged as written, never looked up");
    guard::setResolver({});
  }

  // get() against a loopback server (the loose tier admits loopback): "ok" answers, "big" claims a body
  // past the cap, "mute" never answers.
  std::printf("get:\n");
  {
    QTcpServer server;
    check(server.listen(QHostAddress::LocalHost, 0), "a loopback server listens");
    QByteArray mode;
    QObject::connect(&server, &QTcpServer::newConnection, [&] {
      while (QTcpSocket* sock = server.nextPendingConnection())
        QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, &mode] {
          sock->readAll();
          if (mode == "ok") sock->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok");
          if (mode == "big")
            sock->write("HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(guard::maxFetchBytes() + 1) + "\r\n\r\n" +
                        QByteArray(64 * 1024, 'x'));
        });
    });
    const QUrl url(QStringLiteral("http://127.0.0.1:%1/a.png").arg(server.serverPort()));
    struct Got { bool fired = false; QByteArray body; QString error; qint64 ms = 0; };
    const auto fetch = [&](QObject* ctx, int deadlineMs, int waitMs) {
      auto got = std::make_shared<Got>();
      QElapsedTimer t;
      t.start();
      guard::get(ctx, url, false, [got, t](QByteArray body, QString error) {
        *got = {true, body, error, t.elapsed()};
      }, deadlineMs);
      while (!got->fired && t.elapsed() < waitMs) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
      return got;
    };
    mode = "ok";
    const auto ok = fetch(&app, 5000, 5000);
    check(ok->fired && ok->body == "ok" && ok->error.isEmpty(), "the rig answers: a small body comes back whole");
    mode = "big";
    const auto big = fetch(&app, 5000, 5000);
    check(big->fired && big->body.isEmpty() && !big->error.isEmpty() && big->ms < 2000,
          "a body claimed past the cap is refused on its headers, not buffered to the deadline");
    mode = "mute";
    const auto late = fetch(&app, 300, 5000);
    check(late->fired && late->body.isEmpty() && !late->error.isEmpty() && late->ms < 3000,
          "a server that never answers ends at the deadline, with a reason");
    auto* ctx = new QObject;
    QPointer<QObject> alive(ctx);
    QTimer::singleShot(50, [ctx] { delete ctx; });
    const auto orphan = fetch(ctx, 300, 800);
    check(!alive && !orphan->fired, "a context gone mid-request is never answered");
  }

  checkHostsCorpus();

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures,
              failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
