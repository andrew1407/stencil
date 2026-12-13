// common/fixtures/pair/routes.json through the real responder over a fresh PairHostStore per case,
// the events each step sends matched exactly; then the pair address, the STUN and TURN shapes
// (addresses.json), and the guards that refuse a pair address.
#include "PairResponder.hpp"
#include "ServerClient.hpp"
#include "deepLink.hpp"
#include "fetchGuard.hpp"
#include "pairCorpusParts.hpp"

#include <QJsonDocument>

using namespace stencil::net::pair;

namespace paircorpus {

  namespace {
    void seed(PairHostStore& store, const QJsonArray& entries) {
      for (const QJsonValue& v : entries) {
        const QJsonObject s = v.toObject();
        if (s.value("shared") == QJsonValue(false)) continue;   // the host's alone; this walker has no local side
        PairEntry e{s.value("record").toObject(), s.value("layout"), {}};
        const QJsonObject files = s.value("files").toObject();
        for (auto it = files.begin(); it != files.end(); ++it)
          e.files.insert(it.key(), PairFile{hex(it.value().toObject().value("bodyHex")),
                                            it.value().toObject().value("ext").toString()});
        store.share(e);
      }
    }

    PairRequest requestOf(const QJsonObject& r, const QString& token) {
      PairRequest req{r.value("method").toString(), r.value("path").toString(), r.value("query").toString(),
                      r.value("headers").toObject(), QByteArray()};
      const QString auth = r.value("auth").toString(QStringLiteral("token"));
      if (auth == QLatin1String("token")) req.headers.insert("authorization", "Bearer " + token);
      if (auth == QLatin1String("wrong")) req.headers.insert("authorization", QStringLiteral("Bearer pt_wrong"));
      const QJsonValue json = r.value("json");
      if (json.isArray()) req.body = QJsonDocument(json.toArray()).toJson(QJsonDocument::Compact);
      else if (r.contains("json")) req.body = QJsonDocument(json.toObject()).toJson(QJsonDocument::Compact);
      if (r.contains("bodyHex")) req.body = hex(r.value("bodyHex"));
      return req;
    }

    bool expected(const PairResponse& res, const QJsonObject& want) {
      if (res.status != want.value("status").toInt()) return false;
      const QJsonObject headers = want.value("headers").toObject();
      for (auto it = headers.begin(); it != headers.end(); ++it)
        if (res.headers.value(it.key().toLower()) != it.value()) return false;
      if (want.contains("bodyHex") && res.body != hex(want.value("bodyHex"))) return false;
      if (!want.contains("json")) return true;
      QJsonParseError pe{};
      const QJsonDocument doc = QJsonDocument::fromJson(res.body, &pe);
      return pe.error == QJsonParseError::NoError && matches(doc.object(), true, want.value("json"));
    }
  }  // namespace

  void walkRoutes() {
    const QJsonObject c = corpus("pair/routes.json");
    for (const QJsonValue& cv : c.value("cases").toArray()) {
      const QJsonObject kase = cv.toObject();
      PairHostStore store({});
      store.setCaps(capsWith(kase.value("caps").toObject()));
      // A case's own seed replaces the corpus-wide one (_schema.md).
      seed(store, (kase.contains("seed") ? kase : c).value("seed").toArray());
      QJsonArray events;
      QObject::connect(&store, &PairHostStore::projectEvent, &store, [&events](const QJsonObject& m) { events.append(m); });
      QStringList tokens;
      const PairResponse minted = respond(store, tokens, {"POST", "/auth/token", "", {}, "{}"});
      const QString token = QJsonDocument::fromJson(minted.body).object().value("token").toString();
      bool viewer = kase.value("access").toString() == QLatin1String("view");   // §6b
      // The walker's chat (§6c): shared from a `chat: true` step on, taking every message and answering none;
      // it holds no pictures.
      bool chatOn = false;
      int held = 0;
      const PairChatHook chat{[&chatOn] { return chatOn; }, [&held](const QString&, const QList<PairChatImage>&) { ++held; },
                              [&held] { return held; }, [&held] { return held; },
                              [](const QString&) { return std::optional<PairChatImage>(); }};
      int step = 0;
      for (const QJsonValue& sv : kase.value("steps").toArray()) {
        const QJsonObject s = sv.toObject();
        const QString label = QStringLiteral("route %1 step %2").arg(kase.value("name").toString()).arg(++step);
        events = QJsonArray();
        if (s.contains("unshare")) {
          check(store.unshare(s.value("unshare").toString()), qPrintable(label + " unshares"));
        } else if (s.contains("access")) {
          viewer = s.value("access").toString() == QLatin1String("view");
        } else if (s.contains("chat")) {
          chatOn = s.value("chat").toBool();
          if (!chatOn) held = 0;
        } else {
          const PairResponse res = respond(store, tokens, requestOf(s.value("request").toObject(), token), true, viewer, &chat);
          const bool ok = expected(res, s.value("expect").toObject());
          check(ok, qPrintable(label));
          if (!ok) std::printf("       got: %d %s\n", res.status, res.body.left(300).constData());
        }
        if (s.contains("events"))
          check(matches(events, true, s.value("events")), qPrintable(label + " sends exactly its events"));
      }
    }
  }

  // The guests' caps charge what guests hold: the host's own writes are free, a rewrite swaps its
  // charge, a delete and an unshare give back (browser/tests/net/pair/corpus.test.js); a record too
  // large for one event is never shared (browser/tests/net/pair/hostGuards.test.js).
  void checkCharges() {
    const QJsonObject c = corpus("pair/routes.json");
    PairHostStore store({});
    Caps caps = config().caps;
    caps.maxGuestBytes = 1000;
    store.setCaps(caps);
    seed(store, c.value("seed").toArray());
    QStringList tokens{QStringLiteral("t")};
    const auto put = [&](bool guest, const QString& kind, int n) {
      const PairRequest req{"POST", "/projects/p2/files/" + kind, "ext=png", {{"authorization", "Bearer t"}},
                            QByteArray(n, char(0xab))};
      return respond(store, tokens, req, guest).status;
    };
    check(put(false, "original", 5000) == 201 && store.chargedBytes() == 0, "the host's own editor is never charged");
    check(put(true, "variant1", 800) == 201, "a guest's file within the cap is written");
    check(put(true, "variant1", 900) == 201 && store.chargedBytes() == 900, "a rewrite swaps its own charge");
    const PairResponse over = respond(store, tokens, {"POST", "/projects/p2/files/variant2", "ext=png",
                                                      {{"authorization", "Bearer t"}}, QByteArray(200, 'x')});
    check(over.status == 507 && QJsonDocument::fromJson(over.body).object().value("code") == QLatin1String("internal"),
          "a write past the cap is 507 internal");
    check(store.deleteFile("p2", "variant1").isEmpty() && store.chargedBytes() == 0, "a deleted file gives its bytes back");
    check(put(true, "variant2", 200) == 201, "the freed bytes take a new write");
    store.unshare("p2");
    check(store.chargedBytes() == 0, "an unshared project gives back everything it held");

    // The host's own project whose record could ride no event is refused, never shared (§6).
    int announced = 0;
    QObject::connect(&store, &PairHostStore::projectEvent, &store, [&announced] { ++announced; });
    QJsonObject big{{"id", "big"}, {"name", "Notes"}, {"description", QString(caps.maxRecordBytes, 'd')}};
    check(store.share({big, QJsonValue::Null, {}}).isEmpty() && !store.has("big") && announced == 0,
          "a record over caps.maxRecordBytes is not shared");
    big.insert("description", QStringLiteral("short"));
    check(!store.share({big, QJsonValue::Null, {}}).isEmpty() && store.has("big"), "once it fits, it shares");
  }

  void checkAddress() {
    using stencil::net::ServerClient;
    check(deviceName(QStringLiteral("Studio-Mac.local")) == QLatin1String("Studio-Mac") &&
              deviceName(QStringLiteral(" box.LOCAL ")) == QLatin1String("box") &&
              deviceName(QStringLiteral("host.lan")) == QLatin1String("host") &&
              deviceName(QStringLiteral("box.corp.example.com")) == QLatin1String("box") &&
              deviceName(QStringLiteral("localhost")) == QLatin1String("Stencil") &&
              deviceName(QStringLiteral("LocalHost.localdomain")) == QLatin1String("Stencil") &&
              deviceName(QStringLiteral(".local")) == QLatin1String("Stencil") &&
              deviceName(QString()) == QLatin1String("Stencil"),
          "the desktop's name is its host name's first label, else Stencil");
    const QJsonObject c = corpus("pair/addresses.json");
    for (const QJsonValue& v : c.value("linkIds").toArray()) {
      const QJsonObject e = v.toObject();
      const QString want = e.value("address").isNull() ? QString() : e.value("address").toString();
      check(pairAddress(e.value("linkId").toString()) == want,
            qPrintable(QStringLiteral("link id '%1' names %2").arg(e.value("linkId").toString(), want.isEmpty() ? "none" : want)));
    }
    for (const QJsonValue& v : c.value("addresses").toArray()) {
      const QJsonObject e = v.toObject();
      const QString url = e.value("url").toString();
      const bool want = e.value("pair").toBool();
      check(isPairAddress(url) == want && ServerClient::isPairAddress(url) == want,
            qPrintable(QStringLiteral("'%1' is %2a pair address").arg(url, want ? "" : "not ")));
    }
    for (const QJsonValue& v : c.value("stun").toArray()) {
      const QJsonObject e = v.toObject();
      check(isStunAddress(e.value("stun").toString()) == e.value("valid").toBool(),
            qPrintable(QStringLiteral("'%1' is %2a STUN address").arg(e.value("stun").toString(), e.value("valid").toBool() ? "" : "not ")));
    }
    const QJsonArray turns = c.value("turn").toArray();
    check(!turns.isEmpty(), "the corpus walks TURN addresses");
    for (const QJsonValue& v : turns) {
      const QJsonObject e = v.toObject();
      check(isTurnAddress(e.value("turn").toString()) == e.value("valid").toBool(),
            qPrintable(QStringLiteral("'%1' is %2a TURN address").arg(e.value("turn").toString(), e.value("valid").toBool() ? "" : "not ")));
    }
    const QString addr = pairAddress(QStringLiteral("abcd1234"));
    check(addr == QLatin1String("https://abcd1234.pair.invalid"), "a link id names its pair address");
    check(pairAddress(QStringLiteral("AB")).isEmpty(), "an id outside address.linkIdPattern names none");
    check(isPairAddress(addr) && ServerClient::isPairAddress(addr), "the pair address is one");
    check(!isPairAddress(QStringLiteral("http://abcd1234.pair.invalid")) &&
              !isPairAddress(QStringLiteral("https://abcd1234.pair.invalid.example.com")) &&
              !isPairAddress(QStringLiteral("https://x.pair.invalid")),
          "plain http, a longer name and a short id are not");
    check(ServerClient::normalizeBase(addr) == addr, "the pair address survives normalizeBase unchanged");
    check(ServerClient::isRefusedTarget(addr), "a pair address is never dialled as a server");
    check(!stencil::net::fetchGuard::blockedReason(QUrl(addr + "/x.png"), false).isEmpty(),
          "the fetch guard refuses a pair address");
    const auto kinds = [](const QString& server) {
      QStringList out;
      for (const auto& l : stencil::gui::deepLink::projectShareLinks("P", "", server, "p1")) out << l.url;
      return out.join(' ');
    };
    check(kinds("https://example.org").contains("server=") && !kinds(addr).contains("server=") &&
              !kinds(addr).contains("pair.invalid") && kinds(addr).contains("project=P"),
          "a pair address is never a share link; the project's name still is");
  }

  // A full queue answers 429 before the body is decoded: a malformed post is refused as busy, not parsed.
  void checkChatBusyFirst() {
    const PairChatHook chat{[] { return true; }, [](const QString&, const QList<PairChatImage>&) {},
                            [] { return 1000; }, [] { return 0; }, {}};
    const PairResponse res = chatRoute({"POST", "/pair/chat", "", {}, "not json at all"}, &chat, config().caps);
    check(res.status == 429, "a busy host refuses a chat post before it parses one");
  }

}  // namespace paircorpus
