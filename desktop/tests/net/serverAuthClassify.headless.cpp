// Classifying a connection: which kind of row a reachable origin yields.
#include "serverAuthParts.hpp"
#include "fetchGuard.hpp"

namespace serverauth {

  namespace {
    // A loopback port this process just held and let go: nothing listens there now.
    QString deadOrigin() {
      QTcpServer probe;
      probe.listen(QHostAddress::LocalHost, 0);
      const quint16 port = probe.serverPort();
      probe.close();
      return QStringLiteral("http://127.0.0.1:%1").arg(port);
    }
  }  // namespace

  void checkClassification(MockServer& mock) {
  // ── a REFUSED credential is Expired, not Error ──
  std::printf("classification:\n");
  {
    mock.projectsStatus = 401;   // the token is not a session token…
    mock.tokenStatus = 401;      // …and minting with it is refused too
    ConnectionManager mgr;
    QString err;
    check(!stencil::test::connectNow(mgr, mock.url(), QStringLiteral("stale-token"), err),
          "a refused token does not connect");
    ServerClient* cl = mgr.find(mock.url());
    check(cl != nullptr, "the connection is KEPT after a refusal");
    if (cl) {
      check(cl->getStatus() == ServerClient::Status::EXPIRED,
            "a refused credential is Expired, not Error");
      check(cl->needsReauth(), "…and says it needs re-authentication");
      check(cl->getBase() == ServerClient::normalizeBase(mock.url()), "the URL survives");

      // ── no retry loop: further work leaves it expired and mints nothing ──
      const int before = mock.tokenRequests;
      cl->listProjectsAsync([](bool, QVector<stencil::net::ServerProject>) {});
      pumpFor(150);
      check(cl->getStatus() == ServerClient::Status::EXPIRED, "it stays expired");
      check(mock.tokenRequests == before,
            "an expired client does not re-auth behind the user's back");
    }
  }

  // ── an UNREACHABLE server is Error, and NOT flagged for re-auth ──
  {
    ConnectionManager mgr;
    QString err;
    // A port nothing listens on: the connection fails at the transport.
    const QString dead = deadOrigin();
    check(!stencil::test::connectNow(mgr, dead, QString(), err), "a dead port does not connect");
    const ServerClient* cl = mgr.find(dead);
    check(!cl || cl->getStatus() != ServerClient::Status::EXPIRED, "an unreachable host is not an expired session");
    check(!cl || !cl->needsReauth(), "…and offers no re-auth");
    // …and the toast reads like the browser's: a request that never reached the server has no status, so it
    // carries the TRANSPORT's message rather than a desktop-invented "HTTP 0".
    check(!err.contains(QLatin1String("HTTP 0")), "a dead host never reports \"HTTP 0\"");
    check(!err.isEmpty() && !err.contains(QLatin1String("HTTP")),
          "…it reports what the transport said instead");
  }

  // ── a SAVED login to a server that is down: unreachable, never "session expired" ──
  // A launch reconnects every saved server with its token: a stopped one must not read as a refused sign-in.
  {
    const QString dead = deadOrigin();
    for (const auto kind : {ServerClient::CredentialKind::NONE, ServerClient::CredentialKind::ADMIN}) {
      ConnectionManager mgr;
      QString err;
      const int mintsBefore = mock.tokenRequests;
      check(!stencil::test::connectNow(mgr, dead, QStringLiteral("saved-token"), err, kind), "a saved login to a dead port does not connect");
      check(mgr.find(dead) == nullptr, "…and is dropped as unreachable, not kept as an expired row to sign in again");
      check(!err.isEmpty() && !err.contains(QLatin1String("HTTP 0")), "…saying what the transport said");
      check(mock.tokenRequests == mintsBefore, "…and mints nowhere");
    }
  }
  // A server that answers but faults (500) on the probe is down too: the token was never judged.
  {
    mock.sessionStatus = 500;
    ConnectionManager mgr;
    QString err;
    const int mintsBefore = mock.tokenRequests;
    check(!stencil::test::connectNow(mgr, mock.url(), QStringLiteral("saved-token"), err), "a faulting server does not connect");
    check(mgr.find(mock.url()) == nullptr, "…and is not an expired session");
    check(mock.tokenRequests == mintsBefore, "…and the token is not spent on a doomed mint");
    mock.sessionStatus = 0;
  }
  // A probe answered 404 and its list fallback 404 too judged no token: no mint, as the browser's handshake.
  {
    mock.sessionStatus = 404;
    mock.projectsStatus = 404;
    ConnectionManager mgr;
    QString err;
    const int mintsBefore = mock.tokenRequests;
    check(!stencil::test::connectNow(mgr, mock.url(), QStringLiteral("saved-token"), err), "a server answering 404 twice does not connect");
    check(mock.tokenRequests == mintsBefore, "…and mints nothing: a 404 judged no token");
    mock.sessionStatus = 0;
    mock.projectsStatus = 200;
  }

  // A REST failure reads exactly as the browser words it (connectionManager.js _req): "<METHOD> <path>:
  // HTTP <status>", or the server's own JSON `message`, which the connect toast then wraps.
  {
    ConnectionManager mgr;
    QString err;
    mock.tokenStatus = 500;
    stencil::test::connectNow(mgr, mock.url(), QString(), err);
    mock.tokenStatus = 200;
    check(err == QLatin1String("POST /auth/token: HTTP 500"),
          "a REST failure is worded exactly as the browser words it");
  }

  // ── a live session going stale mid-flight ──
  {
    mock.projectsStatus = 200;
    mock.tokenStatus = 200;
    ConnectionManager mgr;
    QString err;
    check(stencil::test::connectNow(mgr, mock.url(), QString(), err), "a fresh session connects");
    ServerClient* cl = mgr.find(mock.url());
    check(cl && cl->getStatus() == ServerClient::Status::CONNECTED, "…and reads as connected");
    mock.projectsStatus = 401;   // the session lapses on the server
    const int mintsBefore = mock.tokenRequests;
    bool done = false;
    cl->listProjectsAsync([&](bool, QVector<stencil::net::ServerProject>) { done = true; });
    pumpUntil([&] { return done; });
    check(cl->getStatus() == ServerClient::Status::EXPIRED,
          "a live session refused mid-flight becomes Expired");
    check(mock.tokenRequests == mintsBefore,
          "…with no re-mint: an anonymous session has no credential to mint with");
  }

  // ── the ADMIN token path still mints a session ──
  {
    mock.projectsStatus = 401;   // not a session token…
    mock.tokenStatus = 200;      // …but minting with it works: it is the admin token
    ConnectionManager mgr;
    QString err;
    check(stencil::test::connectNow(mgr, mock.url(), QStringLiteral("admin-token"), err),
          "an admin token connects by minting a session");
    ServerClient* cl = mgr.find(mock.url());
    check(cl && cl->getStatus() == ServerClient::Status::CONNECTED, "…and lands Connected");
  }

  // ── a valid token connects normally ──
  {
    mock.projectsStatus = 200;
    mock.tokenStatus = 200;
    ConnectionManager mgr;
    QString err;
    check(stencil::test::connectNow(mgr, mock.url(), QStringLiteral("good-token"), err),
          "a valid session token connects");
    ServerClient* cl = mgr.find(mock.url());
    check(cl && cl->getStatus() == ServerClient::Status::CONNECTED && !cl->needsReauth(),
          "…with no re-auth needed");
  }

  // A redirect is a failure: the bearer never follows it to another host.
  {
    MockServer elsewhere;
    check(elsewhere.listen(), "a second server listens");
    mock.projectsStatus = 200;
    mock.tokenStatus = 200;
    ConnectionManager mgr;
    QString err;
    check(stencil::test::connectNow(mgr, mock.url(), QStringLiteral("good-token"), err), "a session connects");
    mock.redirectTo = elsewhere.url().toUtf8() + "/projects";
    bool done = false, listed = true;
    mgr.find(mock.url())->listProjectsAsync([&](bool ok, QVector<stencil::net::ServerProject>) {
      listed = ok;
      done = true;
    });
    pumpUntil([&] { return done; });
    mock.redirectTo.clear();
    check(done && !listed && elsewhere.requests == 0, "a 302 fails the request and nothing reaches its target");

    // A reply claiming more than the fetch cap is cut off, not buffered.
    mock.claimLength = stencil::net::fetchGuard::maxFetchBytes() + 1;
    done = false;
    listed = true;
    mgr.find(mock.url())->listProjectsAsync([&](bool ok, QVector<stencil::net::ServerProject>) {
      listed = ok;
      done = true;
    });
    pumpUntil([&] { return done; });
    mock.claimLength = 0;
    check(done && !listed, "a reply past the fetch cap fails");
  }
  check(ServerClient::normalizeBase(QStringLiteral("https://me:secret@stencil.example:8090/x")) ==
            QStringLiteral("https://stencil.example:8090"),
        "a base never keeps user:pass@");

  std::printf("server targets (blockedRanges serverTarget, private allowed):\n");
  {
    ConnectionManager mgr;
    QString err;
    check(!stencil::test::connectNow(mgr, QStringLiteral("http://169.254.169.254"), QString(), err) &&
              err == QStringLiteral("refusing a link-local, metadata or reserved server address") && mgr.urls().isEmpty(),
          "a cloud-metadata address is refused before any request");
    check(ServerClient::isRefusedTarget(QStringLiteral("http://[fe80::1]:8090")) &&
              ServerClient::isRefusedTarget(QStringLiteral("https://0.0.0.0")) &&
              ServerClient::isRefusedTarget(QStringLiteral("http://[::ffff:169.254.169.254]")),
          "…as are link-local, unspecified and a mapped metadata address");
    check(!ServerClient::isRefusedTarget(mock.url()) && !ServerClient::isRefusedTarget(QStringLiteral("http://192.168.1.5:8090")) &&
              !ServerClient::isRefusedTarget(QStringLiteral("https://stencil.example")),
          "…while loopback, a LAN server and a name stay reachable");
  }

  }

}  // namespace serverauth
