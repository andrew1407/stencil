// ServerClient walked over common/fixtures/server/exchanges.json: each call builds the corpus request
// exactly (method, path, query, bearer, If-None-Match, body) and reads the corpus answer into its own
// ServerProject without loss. The feed half is serverCorpusFeed.headless.cpp.
#include "serverCorpus.hpp"

#include <QCoreApplication>
#include <QMap>
#include <utility>

using namespace stencil::test;
using stencil::net::ServerClient;
using stencil::net::ServerProject;

void walkFeedCorpus();

namespace {
  const QString P1 = QStringLiteral("p_seed1_a");
  const QString P2 = QStringLiteral("p_seed2_b");
  const QString MISSING = QStringLiteral("p_gone9_z");
  const QString LLM = QStringLiteral("the /llm client is common/fixtures/llm/providerWire/server.json");

  const QStringList WALKED = {
      "session", "session-refused", "token-refused", "token-mint", "token-mint-invite", "list", "list-paged",
      "get", "get-blank", "get-not-modified", "get-missing", "create", "update", "update-layout", "update-name",
      "update-color", "update-color-clear", "update-description", "update-keywords", "update-expiry",
      "update-blank-color", "update-conflict", "update-missing", "delete", "delete-missing", "file-get",
      "file-get-result", "file-get-chat", "file-get-missing", "file-put-original", "file-put-result",
      "file-put-chat", "file-delete", "file-delete-refused"};
  const QMap<QString, QString> NOT_MADE = {
      {"list-limit", "a list walks the cursor without ?limit="},
      {"create-from-page", "a project is created with its size"},
      {"create-from-file", "a project is created with its size"},
      {"llm-info", LLM}, {"llm-chat", LLM}, {"llm-chat-foreign-prompt", LLM}, {"llm-off", LLM}};

  void placed() {
    QSet<QString> all;
    for (const QJsonValue& c : exchanges().value("cases").toArray()) all << c.toObject().value("name").toString();
    QSet<QString> mine(WALKED.begin(), WALKED.end());
    for (const QString& k : NOT_MADE.keys()) mine << k;
    check(!all.isEmpty() && all == mine, "every exchange case is walked or named as not made");
  }

  void auth() {
    CorpusClient ok({"session"}, false);
    bool done = false;
    ok.client->connectAsync(exchanges().value("token").toString(), [&](bool good) { done = good; });
    check(done && ok.client->credentialKind() == ServerClient::CredentialKind::SESSION, "a session token probes");
    ok.finish("session: the corpus exchange");
    CorpusClient bad({"session-refused", "token-refused"}, false);
    done = true;
    bad.client->connectAsync("tok-wrong", [&](bool good) { done = good; });
    check(!done && bad.client->getStatus() == ServerClient::Status::EXPIRED, "a dead token mints once and is refused");
    bad.finish("session-refused + token-refused: the corpus exchanges");
    CorpusClient admin({"token-mint", "token-mint-invite"}, false);
    admin.client->connectAsync(exchanges().value("admin").toString(), [&](bool good) { done = good; },
                               ServerClient::CredentialKind::ADMIN);
    check(done && admin.client->getToken() == answerOf("token-mint").value("json").toObject().value("token").toString(),
          "an admin credential mints the session");
    QString link;
    admin.client->mintInviteAsync([&](bool, QString l) { link = l; });
    check(link == BASE + "#token=" + answerOf("token-mint-invite").value("json").toObject().value("token").toString(),
          "an invite carries the minted token");
    admin.finish("token-mint + token-mint-invite: the corpus exchanges");
  }

  void lists() {
    for (const QString& name : {QStringLiteral("list"), QStringLiteral("list-paged")}) {
      CorpusClient c({name});
      QVector<ServerProject> got;
      bool ok = false;
      c.client->listProjectsAsync([&](bool good, QVector<ServerProject> ps) { ok = good, got = ps; });
      QList<QJsonObject> want;
      for (const QJsonValue& s : caseNamed(name).value("steps").toArray())
        for (const QJsonValue& p : s.toObject().value("response").toObject().value("json").toObject().value("projects").toArray())
          want << p.toObject();
      bool same = ok && got.size() == want.size();
      for (int i = 0; same && i < want.size(); ++i) same = sameRecord(want[i], got[i]);
      check(same, qPrintable(name + ": every record reads back whole"));
      c.finish(qPrintable(name + ": the corpus exchanges"));
    }
  }

  void reads() {
    for (const auto& [name, id] : {std::pair{QStringLiteral("get"), P1}, std::pair{QStringLiteral("get-blank"), P2}}) {
      CorpusClient c({name});
      bool same = false;
      c.client->getProjectAsync(id, [&](bool ok, ServerProject meta, QJsonObject layout) {
        const QJsonObject json = answerOf(name).value("json").toObject();
        same = ok && sameRecord(json.value("project").toObject(), meta) && layout == json.value("layout").toObject();
      });
      check(same, qPrintable(name + ": the record and its layout read back whole"));
      c.finish(qPrintable(name + ": the corpus exchange"));
    }
    CorpusClient nm({"get-not-modified"});
    bool fresh = false;
    nm.client->getProjectAsync(P1, [&](bool ok, ServerProject meta, QJsonObject) { fresh = ok && meta.version == 3; }, 3);
    check(fresh, "a 304 keeps the known version");
    nm.finish("get-not-modified: the corpus exchange");
    CorpusClient gone({"get-missing"});
    bool ok = true;
    gone.client->getProjectAsync(MISSING, [&](bool good, ServerProject, QJsonObject) { ok = good; });
    check(!ok, "a missing project fails the read");
    gone.finish("get-missing: the corpus exchange");
  }

  using Put = std::function<void(ServerClient&, std::function<void(bool, qint64, bool)>)>;
  void put(const QString& name, const Put& run, bool conflict = false) {
    CorpusClient c({name});
    bool ok = false, clash = false;
    qint64 v = -1;
    run(*c.client, [&](bool good, qint64 nv, bool cf) { ok = good, v = nv, clash = cf; });
    const QJsonObject a = answerOf(name);
    const bool want = a.value("status").toInt() == 200;
    check(ok == want && clash == conflict && (!want || v == qint64(a.value("json").toObject().value("version").toDouble())),
          qPrintable(name + ": the outcome and the new version"));
    c.finish(qPrintable(name + ": the corpus exchange"));
  }

  void writes() {
    CorpusClient made({"create"});
    const QJsonObject body = requestOf("create").value("json").toObject();
    QString id;
    made.client->createProjectAsync(body.value("name").toString(), body.value("source").toString(),
                                    body.value("resource").toString(), true, 4, 3,
                                    [&](bool, QString i, qint64) { id = i; });
    check(id == answerOf("create").value("json").toObject().value("id").toString(), "create: the new id");
    made.finish("create: the corpus exchange");
    const QJsonObject lines{{"lines", QJsonArray()}};
    put("update", [&](ServerClient& c, auto d) { c.updateProjectAsync(P1, "Renamed", lines, 3, d); });
    put("update-layout", [&](ServerClient& c, auto d) { c.updateProjectAsync(P1, QString(), lines, 3, d); });
    put("update-name", [](ServerClient& c, auto d) { c.updateProjectNameAsync(P1, "Renamed", 3, d); });
    put("update-color", [](ServerClient& c, auto d) { c.updateProjectColorAsync(P1, "#00aaff", 3, d); });
    put("update-color-clear", [](ServerClient& c, auto d) { c.updateProjectColorAsync(P1, "", 3, d); });
    put("update-description", [](ServerClient& c, auto d) { c.updateProjectDescriptionAsync(P1, "Morning fog", 3, d); });
    put("update-keywords", [](ServerClient& c, auto d) { c.updateProjectKeywordsAsync(P1, {"dock", "gull"}, 3, d); });
    put("update-expiry", [](ServerClient& c, auto d) {
      c.updateProjectFieldsAsync(P1, QJsonObject{{"expiresAt", 4102444800000.0}}, 3, d);
    });
    put("update-blank-color", [](ServerClient& c, auto d) {
      c.updateProjectFieldsAsync(P2, QJsonObject{{"blankColor", "#000000"}}, 1, d);
    });
    put("update-conflict", [](ServerClient& c, auto d) { c.updateProjectNameAsync(P1, "Late", 2, d); }, true);
    put("update-missing", [](ServerClient& c, auto d) { c.updateProjectNameAsync(MISSING, "Late", 0, d); });
    for (const auto& [name, target] : {std::pair{QStringLiteral("delete"), P1}, std::pair{QStringLiteral("delete-missing"), MISSING}}) {
      CorpusClient c({name});
      bool ok = false;
      c.client->deleteProjectAsync(target, [&](bool good) { ok = good; });
      check(ok, qPrintable(name + ": the project is gone"));
      c.finish(qPrintable(name + ": the corpus exchange"));
    }
  }

  void files() {
    for (const QString& name : {QStringLiteral("file-get"), QStringLiteral("file-get-result"),
                                QStringLiteral("file-get-chat"), QStringLiteral("file-get-missing")}) {
      const QStringList seg = requestOf(name).value("path").toString().split('/');
      CorpusClient c({name});
      bool ok = false;
      QByteArray got;
      c.client->downloadFileAsync(seg[2], seg[4], [&](bool good, QByteArray d) { ok = good, got = d; });
      const QJsonObject a = answerOf(name);
      check(ok == (a.value("status").toInt() == 200) && (!ok || got.toHex() == a.value("bodyHex").toString().toLatin1()),
            qPrintable(name + ": the bytes read back whole"));
      c.finish(qPrintable(name + ": the corpus exchange"));
    }
    for (const QString& name : {QStringLiteral("file-put-original"), QStringLiteral("file-put-result"), QStringLiteral("file-put-chat")}) {
      const QJsonObject r = requestOf(name);
      const QStringList seg = r.value("path").toString().split('/');
      const QJsonObject q = r.value("query").toObject();
      CorpusClient c({name});
      bool ok = false;
      c.client->uploadFileAsync(seg[2], seg[4], QByteArray::fromHex(r.value("bodyHex").toString().toLatin1()),
                                q.value("ext").toString(), q.value("w").toString().toInt(), q.value("h").toString().toInt(),
                                [&](bool good) { ok = good; });
      check(ok, qPrintable(name + ": the upload lands"));
      c.finish(qPrintable(name + ": the corpus exchange"));
    }
    for (const QString& name : {QStringLiteral("file-delete"), QStringLiteral("file-delete-refused")}) {
      const QStringList seg = requestOf(name).value("path").toString().split('/');
      CorpusClient c({name});
      bool ok = false;
      c.client->deleteFileAsync(seg[2], seg[4], [&](bool good) { ok = good; });
      check(ok == (answerOf(name).value("status").toInt() == 204), qPrintable(name + ": the outcome"));
      c.finish(qPrintable(name + ": the corpus exchange"));
    }
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  std::printf("server corpus (fixtures/server/):\n");
  placed();
  auth();
  lists();
  reads();
  writes();
  files();
  walkFeedCorpus();
  return failures ? 1 : 0;
}
