// Headless check for the untrusted-fetch SSRF guard (net/fetchGuard) — the desktop port of
// cli/src/net.zig: the host spellings the shared corpus lacks, URLs, a name that does not resolve
// refused, and the request the guard hands out carrying the house timeout and following no
// redirect. The corpus itself is walked by hostsFixtures.headless.cpp. Nothing is fetched.
#include "fetchGuard.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>
#include <cstdio>
#include <iterator>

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

  // The DNS leg, exercised on the one name every machine resolves internally.
  std::printf("resolution:\n");
  check(guard::resolvesToBlocked("localhost", true),
        "a name resolving to loopback is refused when strict");
  check(!guard::resolvesToBlocked("localhost", false),
        "…and allowed when not");
  check(guard::resolvesToBlocked("stencil.invalid", false),
        "a name that resolves to nothing is refused, not left to the fetch");
  bool settled = false;
  QString why;
  guard::checkAsync(&app, QUrl("http://stencil.invalid/a.png"), false, [&](const QString& reason) {
    settled = true;
    why = reason;
  });
  for (int spins = 0; !settled && spins < 2000; ++spins) QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 10);
  check(settled && why.contains(QLatin1String("does not resolve")), "…and so is a URL naming it, before any request");

  checkHostsCorpus();

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures,
              failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
