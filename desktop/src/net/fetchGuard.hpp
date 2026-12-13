#pragma once
// SSRF guard for UNTRUSTED http(s) fetches — port of cli/src/net.zig with its two-tier `strict`:
// the blockedRanges `fetch` policy, loopback allowed only when not strict (a URL the user typed).
// A server the user names is judged by `serverTarget` instead (ServerClient::isRefusedTarget).
#include "blockedRanges.hpp"
#include "webScheme.hpp"

#include <QByteArray>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QNetworkRequest>
#include <QString>
#include <QUrl>
#include <functional>

class QObject;

namespace stencil::net::fetchGuard {

  // A build without the qrc; tests/net/fetchGuard holds it equal to the table.
  inline constexpr int FETCH_TIMEOUT_FALLBACK_MS = 30000;

  // One constants.json NETWORK value, every surface's; 0 in a build without the qrc.
  inline qint64 networkValue(const QString& key) {
    static const QJsonObject table = [] {
      QFile f(QStringLiteral(":/config/constants.json"));
      return f.open(QIODevice::ReadOnly)
          ? QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("NETWORK")).toObject()
          : QJsonObject();
    }();
    return table.value(key).toInteger();
  }

  // ms, NETWORK.fetchTimeoutMs (the browser's bound too). ServerClient and the plan's awaits are
  // held to the same bound.
  inline int fetchTimeoutMs() {
    static const int ms = [] {
      const qint64 v = networkValue(QStringLiteral("fetchTimeoutMs"));
      return v > 0 ? int(v) : FETCH_TIMEOUT_FALLBACK_MS;
    }();
    return ms;
  }

  // Bytes one fetch, server or provider reply body may hold (NETWORK.fetchBodyMaxBytes).
  inline qint64 maxFetchBytes() {
    static const qint64 v = networkValue(QStringLiteral("fetchBodyMaxBytes"));
    return v;
  }

  // The address a literal host names — brackets and a zone ID dropped, the inet_aton spellings
  // read — or a null address for a name.
  QHostAddress hostAddress(const QString& host);

  // A URL (or bare authority) whose host carries a percent-escape that is no IPv6 zone ID. QUrl
  // decodes it on parse, so only the text as typed shows it; every policy refuses it.
  bool hasEscapedHost(const QString& text);

  // A literal host under a policy: refused when either IPv4 reading, or QHostAddress's, is refused.
  bool refusesLiteral(const QString& host, blockedRanges::Policy policy, blockedRanges::Options options);

  // Literal check only (the `fetch` policy, allowLoopback = !strict); a DNS name is covered by
  // resolvesToBlocked().
  bool isBlockedHost(const QString& host, bool strict);

  bool isNumericHost(const QString& host);

  // The name lookup behind resolvesToBlocked and checkAsync: Qt's (QHostInfo) unless a suite installs
  // its own, so the DNS leg runs offline. It answers a name's addresses, none when it does not resolve.
  using Resolver = std::function<QList<QHostAddress>(const QString& host)>;
  void setResolver(Resolver resolver);   // an empty one puts Qt's back

  // Blocking; prefer checkAsync on the GUI thread. A name that resolves to nothing is refused. As in
  // net.zig, a record flipped before Qt's own connect (DNS rebinding) still gets through.
  bool resolvesToBlocked(const QString& host, bool strict);

  QString blockedReason(const QUrl& url, bool strict);

  // `done` always fires asynchronously on `ctx`'s thread, and never once `ctx` is gone.
  void checkAsync(QObject* ctx, const QUrl& url, bool strict,
                  std::function<void(QString reason)> done);

  // NO redirects: a public first hop must not 30x-bounce to an internal host.
  QNetworkRequest request(const QUrl& url);

  // Body capped at maxFetchBytes(), the exchange bounded by `deadlineMs`; `done` fires once on
  // `ctx`'s thread with the body, or an empty body and the reason.
  void get(QObject* ctx, const QUrl& url, bool strict,
           std::function<void(QByteArray body, QString error)> done,
           int deadlineMs = fetchTimeoutMs());

}  // namespace stencil::net::fetchGuard
