// The shared SSRF host corpus (common/fixtures/net/hosts.json) through the real guard:
// each host read as the address it names (or as a name), then judged under all four policy variants
// of net/blockedRanges.json, as a bare literal, for `fetch` inside a URL, and for a server by its URL
// and as the address a name resolved to; an escaped host is refused as typed. A local override
// (tests/fixtureOverrides.json, "net/<name>") replaces verdicts with measured ones.
#include "fetchGuard.hpp"
#include "ServerClient.hpp"

#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>
#include <cstdio>

#include "../support/check.hpp"
#include "../support/fixtureCorpus.hpp"

namespace guard = stencil::net::fetchGuard;
namespace ranges = stencil::net::blockedRanges;

namespace {

  struct Variant {
    const char* key;
    ranges::Policy policy;
    ranges::Options options;
  };

  const Variant VARIANTS[] = {
      {"fetch", ranges::Policy::FETCH, {false, false}},
      {"fetch+allowLoopback", ranges::Policy::FETCH, {true, false}},
      {"serverTarget", ranges::Policy::SERVER_TARGET, {false, false}},
      {"serverTarget+allowPrivate", ranges::Policy::SERVER_TARGET, {false, true}},
  };

  // How a walker writes the host into a URL authority: IPv6 bracketed, a zone's `%` as `%25`.
  QUrl urlFor(QString host) {
    host.replace(QLatin1Char('%'), QStringLiteral("%25"));
    if (host.contains(QLatin1Char(':')) && !host.startsWith(QLatin1Char('['))) host = '[' + host + ']';
    return QUrl(QStringLiteral("http://%1/x.png").arg(host));
  }

  // An escaped host, written as is: every entry point that holds the text refuses it. QUrl decodes
  // it on parse, so a URL's guard judges the decoded host, which is the one dialled.
  QString escapedDisagreements(const QString& host) {
    QStringList out;
    const QString url = QStringLiteral("http://%1/x.png").arg(host);
    if (guard::isNumericHost(host) || !guard::hasEscapedHost(url)) out << QStringLiteral("not read as escaped");
    for (const Variant& v : VARIANTS)
      if (!guard::refusesLiteral(host, v.policy, v.options)) out << QStringLiteral("%1 literal").arg(v.key);
    if (!guard::isBlockedHost(host, false) || !guard::isBlockedHost(host, true)) out << QStringLiteral("isBlockedHost");
    if (!stencil::net::ServerClient::isRefusedTarget(url)) out << QStringLiteral("server target");
    for (const bool strict : {true, false})
      if (guard::blockedReason(QUrl(url), strict) != guard::blockedReason(QUrl("http://" + QUrl(url).host() + "/x.png"), strict))
        out << QStringLiteral("a URL judged other than its decoded host");
    return out.join(QStringLiteral("; "));
  }

  // Every way this case disagrees with its expectation, "" when none.
  QString disagreements(const QString& host, const QJsonValue& address, const QJsonObject& expect, bool loopbackName) {
    QStringList out;
    if (address.isNull()) {
      if (guard::isNumericHost(host)) out << QStringLiteral("a name read as a literal");
      for (const Variant& v : VARIANTS)
        if (guard::refusesLiteral(host, v.policy, v.options)) out << QStringLiteral("a name judged under %1").arg(v.key);
      if (guard::isBlockedHost(host, false) || guard::isBlockedHost(host, true) != loopbackName)
        out << QStringLiteral("a name judged wrong before resolving");
      return out.join(QStringLiteral("; "));
    }
    if (guard::hostAddress(host) != QHostAddress(address.toString()))
      out << QStringLiteral("read as %1").arg(guard::hostAddress(host).toString());
    for (const Variant& v : VARIANTS) {
      const bool want = expect.value(QLatin1String(v.key)).toString() == QLatin1String("block");
      if (guard::refusesLiteral(host, v.policy, v.options) != want) out << QStringLiteral("%1 literal").arg(v.key);
      // A server name that resolves to this address is judged as the literal is (ConnectionManager).
      if (v.policy == ranges::Policy::SERVER_TARGET && v.options.allowPrivate &&
          stencil::net::ServerClient::refusesResolved({QHostAddress(address.toString())}) != want)
        out << QStringLiteral("%1 resolved").arg(v.key);
      if (v.policy == ranges::Policy::SERVER_TARGET && v.options.allowPrivate && urlFor(host).isValid() &&
          stencil::net::ServerClient::isRefusedTarget(urlFor(host).toString()) != want)
        out << QStringLiteral("%1 server URL").arg(v.key);
      if (v.policy != ranges::Policy::FETCH) continue;
      const bool strict = !v.options.allowLoopback;
      if (!guard::blockedReason(urlFor(host), strict).isEmpty() != want) out << QStringLiteral("%1 URL").arg(v.key);
      if (guard::isBlockedHost(host, strict) != want) out << QStringLiteral("%1 host").arg(v.key);
    }
    return out.join(QStringLiteral("; "));
  }

}  // namespace

void checkHostsCorpus() {
  std::printf("host corpus (fixtures/net/hosts.json, net/blockedRanges.json):\n");
  check(ranges::tableError().isEmpty(), "the net/blockedRanges.json qrc alias loads");
  const QJsonArray cases = readJsonFile(corpusPath("net/hosts.json")).array();
  check(cases.size() >= 80, qPrintable(QStringLiteral("hosts.json holds %1 cases").arg(cases.size())));
  int overridden = 0;
  for (const QJsonValue& cv : cases) {
    const QJsonObject c = cv.toObject();
    const QString name = c.value("name").toString(), host = c.value("host").toString();
    QJsonObject expect = c.value("expect").toObject();
    const FixtureOverride ov = findOverride(QStringLiteral("net"), name);
    if (ov.present) {
      ++overridden;
      const QJsonObject local = ov.verdict.toObject();
      for (auto it = local.begin(); it != local.end(); ++it) expect.insert(it.key(), it.value());
    }
    const QString wrong = c.value("escaped").toBool()
        ? escapedDisagreements(host)
        : disagreements(host, c.value("address"), expect, c.value("loopbackName").toBool());
    check(wrong.isEmpty(), qPrintable(QStringLiteral("%1 (%2)%3%4").arg(name, host, ov.present ? " [override]" : "",
                                                                         wrong.isEmpty() ? "" : " — " + wrong)));
  }
  std::printf("  local overrides %d\n", overridden);
}
