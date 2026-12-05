// Headless check of the cross-front-end "Open in…" links: the stencil:// URL grammar (launchOptions
// parseStencilUrl), the Telegram start-payload codec, and the browser-fragment URL builder's
// percent-encoding. GOLDEN VECTORS — duplicated verbatim in browser/tests/core/launch/deepLink.test.js and
// bot/tests/Stencil.TelegramBot.Tests/Links/DeepLinkCodecTests.cs. Keep the three in sync.
#include "deepLink.hpp"
#include "launchOptions.hpp"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>
#include <cstdio>

using namespace stencil::gui;

static int failures = 0;
static void check(bool ok, const char* msg) {
  std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", msg);
  if (!ok) ++failures;
}

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  // ── a link given as the positional argument keeps its script, and says when one was dropped ──
  {
    stencil::gui::LaunchOptions o;
    adoptLinkOptions(o, parseStencilUrl(QUrl(QStringLiteral("stencil://open?script=%40filter%20bw"))));
    check(o.script == QStringLiteral("@filter bw") && !o.empty(), "a cold launch keeps the link's script");
    stencil::gui::LaunchOptions over;
    adoptLinkOptions(over, parseStencilUrl(QUrl(QStringLiteral("stencil://open?script=") +
                                                QString(stencil::gui::launchScriptMaxChars() + 1, QLatin1Char('a')))));
    check(over.scriptDropped && over.script.isEmpty(), "…and says when it was over the cap");
  }

  // ── a link's source and layout are a page's choice, so they are fetched strict; argv's are not ──
  {
    stencil::gui::LaunchOptions typed;
    check(!typed.srcFromLink && !typed.layoutFromLink, "a typed --src is fetched with the loose guard");
    stencil::gui::LaunchOptions o;
    adoptLinkOptions(o, parseStencilUrl(QUrl(QStringLiteral("stencil://open?src=http%3A%2F%2F127.0.0.1%3A9%2Fa.png"))));
    check(o.srcFromLink && !o.src.isEmpty(), "a link-delivered source is marked as the link's");
    stencil::gui::LaunchOptions mixed;
    mixed.src = QStringLiteral("http://localhost:8080/typed.png");
    adoptLinkOptions(mixed, parseStencilUrl(QUrl(QStringLiteral("stencil://open?layout=https%3A%2F%2Fe.example%2Fl.json"))));
    check(!mixed.srcFromLink && mixed.src.endsWith(QStringLiteral("typed.png")),
          "a typed --src beside a link that names none keeps the loose guard");
    check(mixed.layoutFromLink && !mixed.layout.isEmpty(), "…while the link's layout is fetched strict");
  }

  // ── parseStencilUrl grammar ──
  {
    const LaunchOptions o = parseStencilUrl(QUrl(
        "stencil://open?server=http%3A%2F%2Flocalhost%3A8090&id=p_1a2b3c_x1&version=7&incognito=1"));
    check(o.serverUrl == "http://localhost:8090", "server url decoded");
    check(o.serverProjectId == "p_1a2b3c_x1", "project id decoded");
    check(o.serverVersion == 7, "the link's version rides along");
    check(parseStencilUrl(QUrl("stencil://open?server=http%3A%2F%2Fh&id=p&version=-3")).serverVersion == 0, "a junk version is none");
    check(o.incognito, "incognito flag decoded");
    check(o.src.isEmpty(), "server+id: no src");
    check(!o.empty(), "server link is not empty()");
  }
  {
    const LaunchOptions o = parseStencilUrl(QUrl(
        "stencil://open?src=https%3A%2F%2Fx.example%2Fa.png&layout=%7B%22lines%22%3A%5B%5D%7D&frame=3"));
    check(o.src == "https://x.example/a.png", "src decoded");
    check(o.layoutJson == "{\"lines\":[]}", "inline layout decoded");
    check(o.frame == 3, "frame decoded");
    check(o.serverUrl.isEmpty() && o.serverProjectId.isEmpty(), "src link: no server");
    check(!o.incognito, "incognito defaults off");
  }
  {
    // server+id beat src (the server copy is canonical).
    const LaunchOptions o = parseStencilUrl(
        QUrl("stencil://open?server=h&id=p_1&src=https%3A%2F%2Fignored.example%2Fa.png"));
    check(o.serverUrl == "h" && o.serverProjectId == "p_1", "server wins over src");
    check(o.src.isEmpty(), "src ignored when server present");
  }
  {
    const LaunchOptions bad = parseStencilUrl(QUrl("https://not-stencil.example/x"));
    check(bad.empty(), "non-stencil scheme yields empty options");
    const LaunchOptions junk = parseStencilUrl(QUrl("stencil://open?frame=zzz"));
    check(junk.empty(), "junk-only query yields empty options");
    // Links are remotely clickable — a local path must never ride the src param.
    const LaunchOptions local = parseStencilUrl(QUrl("stencil://open?src=%2Fetc%2Fpasswd"));
    check(local.src.isEmpty(), "local-path src is dropped");
    const LaunchOptions dataUrl = parseStencilUrl(
        QUrl("stencil://open?src=data%3Aimage%2Fpng%3Bbase64%2CAAA"));
    check(dataUrl.src == "data:image/png;base64,AAA", "data: src is kept");
  }
  check(deepLink::launchLimit(QStringLiteral("inlineWarnChars")) > 0 &&
            deepLink::launchLimit(QStringLiteral("inlineWarnChars")) < deepLink::launchLimit(QStringLiteral("inlineMaxChars")),
        "the inline hand-off caps are constants.json LAUNCH, warn below refuse");
  {
    // The inline layout is parsed as JSON downstream, so it takes the same 32 MiB cap
    // as the browser hand-off payload — one char over and the field is dropped.
    QUrl u("stencil://open");
    QUrlQuery q;
    q.addQueryItem("layout",
                   QString(deepLink::browserLaunchPayloadMax() + 1, QLatin1Char('A')));
    u.setQuery(q);
    check(parseStencilUrl(u).layoutJson.isEmpty(), "over-limit inline layout is dropped");
    QUrlQuery ok;
    ok.addQueryItem("layout", QStringLiteral("{\"lines\":[]}"));
    u.setQuery(ok);
    check(parseStencilUrl(u).layoutJson == "{\"lines\":[]}", "…while a small one still rides");
  }

  // ── a script riding the link (script=; scriptMode= is read by no one), capped at LAUNCH.scriptMaxChars ──
  {
    check(launchScriptMaxChars() == 200000, "the cap is constants.json LAUNCH.scriptMaxChars");
    const LaunchOptions alone =
        parseStencilUrl(QUrl("stencil://open?script=%40crop%2010%25%0A&scriptMode=open"));
    check(!alone.empty(), "a script-only link is a launch");
    check(alone.script == "@crop 10%\n", "script decoded");
    const LaunchOptions run = parseStencilUrl(
        QUrl("stencil://open?src=https%3A%2F%2Fx.example%2Fa.png&script=%40crop%2010%25&incognito=1"));
    check(run.src == "https://x.example/a.png" && run.script == "@crop 10%" && run.incognito,
          "a script rides beside a picture");
    QUrl u("stencil://open");
    QUrlQuery q;
    q.addQueryItem("script", QString(launchScriptMaxChars() + 1, QLatin1Char('a')));
    u.setQuery(q);
    const LaunchOptions over = parseStencilUrl(u);
    check(over.script.isEmpty() && over.scriptDropped && !over.empty(),
          "an over-cap script is dropped, and the launch says so");
    QUrlQuery fit;
    fit.addQueryItem("script", QString(launchScriptMaxChars(), QLatin1Char('a')));
    u.setQuery(fit);
    check(parseStencilUrl(u).script.size() == launchScriptMaxChars(), "…while one at the cap rides");
    check(parseStencilUrl(QUrl("stencil://open?script=")).empty(), "an empty script is no launch");
  }

  // ── Telegram start-payload codec (shared golden vectors) ──
  {
    struct Vec { const char* url; const char* id; const char* expected; };
    const Vec vectors[] = {
        // loopback keeps http by default → scheme dropped, host|id encoded
        {"localhost:8090", "p_1a2b3c_x1", "1bG9jYWxob3N0OjgwOTB8cF8xYTJiM2NfeDE"},
        // bare remote host defaults to https → scheme dropped
        {"stencil.example.com", "p_1a2b3c_x1",
         "1c3RlbmNpbC5leGFtcGxlLmNvbXxwXzFhMmIzY194MQ"},
        // explicit http on a remote host is NOT the default → full origin kept
        {"http://stencil.example.com", "p_1", "1aHR0cDovL3N0ZW5jaWwuZXhhbXBsZS5jb218cF8x"},
        // https on a remote host IS the default → dropped, port kept
        {"https://stencil.example.com:8443", "p_1", "1c3RlbmNpbC5leGFtcGxlLmNvbTo4NDQzfHBfMQ"},
        // 47 plaintext bytes → exactly 64 payload chars (the boundary)
        {"https://hoooooooooooooooooooooooooooooooooooooooooo", "p_1",
         "1aG9vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb3xwXzE"},
    };
    for (const Vec& v : vectors) {
      const QString got = deepLink::encodeTelegramStartPayload(v.url, v.id);
      check(got == QString::fromLatin1(v.expected), v.url);
      check(got.size() <= deepLink::TELEGRAM_START_LIMIT, "within the 64-char limit");
    }
    // 48 plaintext bytes → 65 payload chars → overflow → empty
    const QString host = QStringLiteral("https://h") + QString(43, QLatin1Char('o'));
    check(deepLink::encodeTelegramStartPayload(host, "p_1").isEmpty(),
          "overflow yields empty payload");
    check(deepLink::buildTelegramLink("stencil_bot", "1abc") ==
              "https://t.me/stencil_bot?start=1abc",
          "t.me link composition");
  }

  // ── browser-fragment URL builder ──
  {
    QJsonObject server;
    server["url"] = "http://localhost:8090";
    server["id"] = "p_1";
    QJsonObject payload;
    payload["server"] = server;
    payload["incognito"] = true;
    const QString url =
        deepLink::buildBrowserLaunchUrl("http://localhost:8080/", payload);
    check(url.startsWith("http://localhost:8080#stencil="),
          "base trimmed + fragment prefix present");
    // The receiver does JSON.parse(decodeURIComponent(fragment)) — emulate it.
    const QString enc = url.mid(url.indexOf("#stencil=") + int(qstrlen("#stencil=")));
    const QByteArray json = QByteArray::fromPercentEncoding(enc.toLatin1());
    const QJsonObject back = QJsonDocument::fromJson(json).object();
    check(back.value("incognito").toBool(), "fragment JSON round-trips (incognito)");
    check(back.value("server").toObject().value("id").toString() == "p_1",
          "fragment JSON round-trips (server.id)");
  }
  {
    // Over the shared 32 MiB payload cap → empty string, never a fragment URL.
    QJsonObject payload;
    payload["dataUrl"] = QStringLiteral("data:image/png;base64,") +
                         QString(deepLink::browserLaunchPayloadMax(), QLatin1Char('A'));
    check(deepLink::buildBrowserLaunchUrl("http://localhost:8080/", payload).isEmpty(),
          "over-limit launch payload yields empty url");
  }

  // ── "Copy ›" links: each a stencil:// URI this app opens as the picture it names ──
  {
    const auto links = deepLink::projectShareLinks(QStringLiteral("My Plan~1"), QStringLiteral("https://cdn.example/a.png?x=1"),
                                                   QStringLiteral("https://srv.example"), QStringLiteral("p_1"));
    check(links.size() == 3 && links[0].kind == deepLink::ShareLinkKind::NAME && links[2].kind == deepLink::ShareLinkKind::SERVER,
          "name, source and server links, in that order");
    check(links[0].url == QStringLiteral("stencil://open?project=My+Plan%7E1"), "the name rides form-encoded, as URLSearchParams writes it");
    const LaunchOptions byName = parseStencilUrl(QUrl(links[0].url));
    check(byName.project == QStringLiteral("My Plan~1") && byName.serverUrl.isEmpty(), "the name link opens the local project by name");
    const LaunchOptions bySource = parseStencilUrl(QUrl(links[1].url));
    check(bySource.src == QStringLiteral("https://cdn.example/a.png?x=1"), "the source link opens the picture at that URL");
    const LaunchOptions byServer = parseStencilUrl(QUrl(links[2].url));
    check(byServer.serverUrl == QStringLiteral("https://srv.example") && byServer.serverProjectId == QStringLiteral("p_1"),
          "the server link opens the server project");
    check(deepLink::projectShareLinks(QStringLiteral(" "), QStringLiteral("data:image/png;base64,AA"), QString(), QStringLiteral("x")).empty(),
          "no name, a data: source and no server make no link");
    check(deepLink::projectShareLinks(QString(), QStringLiteral("https://"), QString(), QString()).empty() &&
          deepLink::projectShareLinks(QString(), QStringLiteral("https://a b"), QString(), QString()).empty(),
          "a bare scheme or a source with a space is no link (the browser's rule)");
  }

  std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures,
              failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
