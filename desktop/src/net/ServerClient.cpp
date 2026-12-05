#include "ServerClient.hpp"
#include "PairConfig.hpp"
#include "fetchGuard.hpp"

#include <QHostAddress>
#include <QJsonDocument>
#include <QUrl>

namespace stencil::net {

  ServerClient::ServerClient(const QString& url)
      : transport(std::make_unique<QnamTransport>()), base(normalizeBase(url)) {}

  ServerClient::ServerClient(const QString& url, std::unique_ptr<RequestTransport> transport)
      : transport(std::move(transport)), base(normalizeBase(url)) {}

  // The transport goes first: a reply it settles while dying must still find every other member.
  ServerClient::~ServerClient() { transport.reset(); }

  bool ServerClient::isRefusedTarget(const QString& base) {
    if (isPairAddress(base) || fetchGuard::hasEscapedHost(base)) return true;
    return fetchGuard::refusesLiteral(QUrl(base).host(), blockedRanges::Policy::SERVER_TARGET, {false, true});
  }

  bool ServerClient::isPairAddress(const QString& base) { return pair::isPairAddress(base); }

  bool ServerClient::isLoopbackHost(const QString& host) {
    if (host.isEmpty()) return false;
    if (host.compare("localhost", Qt::CaseInsensitive) == 0) return true;
    if (host.endsWith(".localhost", Qt::CaseInsensitive)) return true;
    const QHostAddress addr(host);
    return !addr.isNull() && addr.isLoopback();
  }

  bool ServerClient::isInsecureRemote(const QString& base) {
    const QUrl u(base);
    return u.scheme().compare("http", Qt::CaseInsensitive) == 0 && !isLoopbackHost(u.host());
  }

  QString ServerClient::normalizeBase(const QString& raw) {
    QString s = raw.trimmed();
    if (s.isEmpty()) return s;
    if (!s.startsWith("http://", Qt::CaseInsensitive) &&
        !s.startsWith("https://", Qt::CaseInsensitive)) {
      // Bare host gets https, EXCEPT loopback (dev servers speak plaintext and never leave the machine).
      const QString host = QUrl("http://" + s).host();
      s = (isLoopbackHost(host) ? QStringLiteral("http://") : QStringLiteral("https://")) + s;
    }
    // user:pass@ would ride into QSettings, toasts and every request; the origin carries none.
    const QUrl u = QUrl(s).adjusted(QUrl::RemoveUserInfo);
    return u.scheme() + "://" + u.authority();
  }

  QString ServerClient::splitInviteToken(const QString& raw, QString& token) {
    token.clear();
    const int hash = raw.indexOf('#');
    if (hash < 0) return raw;
    const QString frag = raw.mid(hash + 1);
    if (!frag.startsWith(QLatin1String("token="))) return raw;
    token = QUrl::fromPercentEncoding(frag.mid(6).toUtf8());
    return raw.left(hash);
  }

  QString ServerClient::inviteLink(const QString& base, const QString& token) {
    return base + "#token=" + token;
  }

  QString ServerClient::kindTag(CredentialKind k) {
    return k == CredentialKind::ADMIN     ? QStringLiteral("admin")
           : k == CredentialKind::SESSION ? QStringLiteral("session")
                                          : QString();
  }

  ServerClient::CredentialKind ServerClient::kindFromTag(const QString& tag) {
    if (tag == QLatin1String("admin")) return CredentialKind::ADMIN;
    if (tag == QLatin1String("session")) return CredentialKind::SESSION;
    return CredentialKind::NONE;
  }

  namespace {
    // Browser parity (net/connectionManager.js _req): "<METHOD> <path>: <why>", <why> = the server's JSON
    // `message` or "HTTP <status>"; a request that never reached the server shows the transport's message, never "HTTP 0".
    QString restError(const QByteArray& method, const QString& path, int status,
                             const QByteArray& body, const QString& transport) {
      if (status == 0)
        return transport.isEmpty() ? QStringLiteral("the request never reached the server")
                                   : transport;
      QString why = QJsonDocument::fromJson(body).object().value("message").toString();
      if (why.isEmpty()) why = QStringLiteral("HTTP %1").arg(status);
      const int q = path.indexOf('?');   // the browser reports the path, never its query
      return QString("%1 %2: %3").arg(QLatin1String(method), q < 0 ? path : path.left(q), why);
    }
  }  // namespace

  TransportRequest ServerClient::buildRequest(const QByteArray& method, const QString& path,
                                              const QByteArray& body, const QString& contentType,
                                              const QString& bearer) const {
    const QString& tok = bearer.isEmpty() ? token : bearer;
    return TransportRequest{method, QUrl(base + path), body, contentType, tok, QByteArray()};
  }

  void ServerClient::requestAsync(const QByteArray& method, const QString& path,
                                  const QByteArray& body, const QString& contentType,
                                  std::function<void(int status, QByteArray body)> done,
                                  bool retried, const QByteArray& ifNoneMatch) {
    TransportRequest req = buildRequest(method, path, body, contentType);
    req.ifNoneMatch = ifNoneMatch;
    // The transport is owned by this client: when the client dies its replies go with it and
    // this never runs on a dangling `this`.
    transport->send(req,
                     [this, method, path, body, contentType, retried,
                      done = std::move(done)](TransportReply reply) mutable {
                       const int status = reply.status;
                       const QByteArray data = reply.body;
                       if (!isOkStatus(status) && status != 304)   // a 304 is a revalidation, no error
                         err = restError(method, path, status, data, reply.transportError);
                       const bool refused = isAuthStatus(status);
                       // A minted session dies with a server restart — re-mint with the credential once and retry in place.
                       if (refused && this->status == Status::CONNECTED && !retried &&
                           !credential.isEmpty() && path != QLatin1String("/auth/token")) {
                         token = credential;
                         requestAsync("POST", "/auth/token", "{}", "application/json",
                                      [this, method, path, body, contentType,
                                       done = std::move(done)](int mint, QByteArray mb) mutable {
                                        const QString tok = QJsonDocument::fromJson(mb)
                                                                .object().value("token").toString();
                                        if (!isOkStatus(mint) || tok.isEmpty()) {
                                          done(mint, {});
                                          return;
                                        }
                                        token = tok;
                                        requestAsync(
                                            method, path, body, contentType,
                                            [this, done = std::move(done)](int st, QByteArray rb) {
                                              // It minted AND the session works: an admin token (browser parity).
                                              if (isOkStatus(st))
                                                kind = CredentialKind::ADMIN;
                                              done(st, rb);
                                            },
                                            /*retried=*/true);
                                      },
                                      /*retried=*/true);
                         return;
                       }
                       // Refused mid-flight and past rescue is EXPIRED, not a dead server. One warning, on the way in.
                       if (refused && this->status == Status::CONNECTED) {
                         this->status = Status::EXPIRED;
                         qWarning("stencil: session on %s expired — reconnect to sign in again",
                                  qPrintable(base));
                       }
                       done(status, data);
                     });
  }

  void ServerClient::mintInviteAsync(std::function<void(bool, QString)> done) {
    if (isPairAddress(base)) {
      err = "a pairing has no invite links";
      done(false, QString());
      return;
    }
    if (credential.isEmpty()) {
      err = "no credential to mint an invite with";
      done(false, QString());
      return;
    }
    // The mint carries the CREDENTIAL as bearer so the invited session outlives this one.
    transport->send(buildRequest("POST", "/auth/token", QByteArray("{\"label\":\"invite\"}"),
                                 "application/json", credential),
                     [this, done = std::move(done)](TransportReply reply) {
                       const int status = reply.status;
                       const QByteArray body = reply.body;
                       const QString tok =
                           QJsonDocument::fromJson(body).object().value("token").toString();
                       const QString transport = reply.transportError;
                       if (!isOkStatus(status) || tok.isEmpty()) {
                         err = restError("POST", "/auth/token", status, body, transport);
                         done(false, QString());
                         return;
                       }
                       done(true, inviteLink(base, tok));
                     });
  }
}  // namespace stencil::net

