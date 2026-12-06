// The reply-picture half of the corpus walk (common/fixtures/llm/replyImages/, llm-providers.md §6.6): each case's
// canned reply through the REAL desktop client, its text or typed error, then the pictures kept in order and the
// count dropped. Browser twin: the replyImages walk in browser/tests/llm/llmWireFixtures.test.js.
#include "LlmClient.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

#include "../../support/check.hpp"
#include "../../support/fixtureCorpus.hpp"

using namespace stencil::llm;

namespace {

  // Answers every POST with the case's canned body; the request itself is the providerWire walk's to compare.
  struct CannedTransport : LlmTransport {
    int status = 200;
    QByteArray response;
    void postJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&, const QByteArray&,
                  std::function<void(int, QByteArray, QString)> cb) override {
      cb(status, response, QString());
    }
    void getJson(const QUrl&, const QList<QPair<QByteArray, QByteArray>>&,
                 std::function<void(int, QByteArray, QString)>) override {}
  };

  QString providerKey(const QString& wire) {
    if (wire == "openai") return QStringLiteral("openai-compat");
    if (wire == "server") return QStringLiteral("stencil-server");
    return wire;
  }

  LlmReply replyFor(const QJsonObject& c) {
    const QJsonObject s = c.value("settings").toObject();
    LlmSettings cfg;
    cfg.provider = providerKey(c.value("provider").toString());
    cfg.baseUrl = s.value("baseUrl").toString();
    cfg.serverUrl = s.value("serverUrl").toString();
    cfg.model = s.value("model").toString();
    cfg.apiKey = s.value("apiKey").toString();
    QVector<ChatMessage> msgs;
    for (const QJsonValue& mv : c.value("chat").toObject().value("messages").toArray())
      msgs.append({mv.toObject().value("role").toString(), mv.toObject().value("text").toString(), {}});
    CannedTransport t;
    t.response = QJsonDocument(c.value("response").toObject()).toJson(QJsonDocument::Compact);
    LlmClient client(&t);
    const QString token = c.value("token").toString();
    client.setServerTokenResolver([token](const QString&) { return token; });
    LlmReply got;
    client.chat(cfg, msgs, c.value("chat").toObject().value("system").toString(), [&](LlmReply r) { got = r; });
    return got;
  }

}  // namespace

void walkReplyImages(int& walked) {
  std::printf("llm/replyImages/cases.json:\n");
  bool ok = false;
  const QJsonArray cases = readJsonFile(corpusPath("llm/replyImages/cases.json"), &ok).array();
  check(ok && !cases.isEmpty(), "replyImages/cases.json loads");
  for (const QJsonValue& cv : cases) {
    const QJsonObject c = cv.toObject();
    const QString name = c.value("name").toString();
    ++walked;
    const LlmReply got = replyFor(c);
    if (c.contains("expectError")) {
      check(!got.ok && got.failure == LlmFailure::BAD_RESPONSE, qPrintable(name + ": a bad reply"));
      check(got.images.isEmpty(), qPrintable(name + ": no pictures on an error"));
      continue;
    }
    check(got.ok && got.text == c.value("expectReply").toString(), qPrintable(name + ": the reply text"));
    const QJsonArray want = c.value("expectImages").toArray();
    bool same = got.images.size() == want.size();
    for (int i = 0; same && i < want.size(); ++i) {
      const QJsonObject w = want.at(i).toObject();
      same = got.images[i].mediaType == w.value("mediaType").toString() &&
             got.images[i].data == w.value("data").toString().toLatin1();
    }
    check(same, qPrintable(name + ": the kept pictures, in order"));
    check(got.dropped == c.value("expectDropped").toInt(0),
          qPrintable(QStringLiteral("%1: dropped %2, want %3").arg(name).arg(got.dropped).arg(c.value("expectDropped").toInt(0))));
  }
}
