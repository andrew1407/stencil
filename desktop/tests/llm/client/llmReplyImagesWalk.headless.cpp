// The reply-picture half of the corpus walk (common/fixtures/llm/replyImages/, llm-providers.md §6.6): each case's
// canned reply through the REAL desktop client, its text or typed error, then the pictures kept in order and the
// count dropped. Browser twin: the replyImages walk in browser/tests/llm/llmWireFixtures.test.js.
#include "LlmClient.hpp"
#include "replyImages.hpp"

#include <QHash>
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
      msgs.append(ChatMessage{mv.toObject().value("role").toString(), mv.toObject().value("text").toString(), {}});
    CannedTransport t;
    t.response = QJsonDocument(c.value("response").toObject()).toJson(QJsonDocument::Compact);
    LlmClient client(&t);
    const QString token = c.value("token").toString();
    client.setServerTokenResolver([token](const QString&) { return token; });
    LlmReply got;
    client.chat(cfg, msgs, c.value("chat").toObject().value("system").toString(), [&](LlmReply r) { got = r; });
    return got;
  }

  // `payloads`: each placeholder string becomes the base64 of `bytes` bytes, the head's bytes first, zeros after.
  QJsonValue withPayloads(const QJsonValue& v, const QHash<QString, QString>& texts) {
    if (v.isString()) return texts.value(v.toString(), v.toString());
    if (v.isArray()) {
      QJsonArray out;
      for (const QJsonValue& i : v.toArray()) out.append(withPayloads(i, texts));
      return out;
    }
    if (!v.isObject()) return v;
    QJsonObject out = v.toObject();
    for (auto it = out.begin(); it != out.end(); ++it) it.value() = withPayloads(it.value(), texts);
    return out;
  }

  QJsonObject expanded(const QJsonObject& c) {
    QHash<QString, QString> texts;
    const QJsonObject payloads = c.value("payloads").toObject();
    for (auto it = payloads.begin(); it != payloads.end(); ++it) {
      QByteArray bytes = QByteArray::fromBase64(it.value().toObject().value("head").toString().toLatin1());
      bytes.append(QByteArray(qint64(it.value().toObject().value("bytes").toDouble()) - bytes.size(), '\0'));
      texts.insert(it.key(), QString::fromLatin1(bytes.toBase64()));
    }
    return texts.isEmpty() ? c : withPayloads(c, texts).toObject();
  }

}  // namespace

void walkReplyImages(int& walked) {
  std::printf("llm/replyImages/cases.json:\n");
  bool ok = false;
  const QJsonArray cases = readJsonFile(corpusPath("llm/replyImages/cases.json"), &ok).array();
  check(ok && !cases.isEmpty(), "replyImages/cases.json loads");
  for (const QJsonValue& cv : cases) {
    const QJsonObject c = expanded(cv.toObject());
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

namespace {
  // `bytes` decoded bytes of base64 opening with `signature`, zeros after it.
  QString payload(const QByteArray& signature, qint64 bytes) {
    return QString::fromLatin1((signature + QByteArray(bytes - signature.size(), '\0')).toBase64());
  }
}  // namespace

// Pictures the size models send (the corpus holds 16 KiB): kept up to each cap, dropped a byte past it.
void checkReplyImageSizes() {
  std::printf("reply pictures at size:\n");
  const ReplyImageCaps& caps = replyImageCaps();
  const QByteArray png = QByteArray::fromHex("89504e470d0a1a0a"), webm = QByteArray::fromHex("1a45dfa3");
  const auto kept = [](const QString& b64) {
    const std::optional<ChatImage> got = replyImageOf(QString(), b64);
    return got && got->data == b64.toLatin1();
  };
  check(kept(payload(png, 300 * 1024)), "a 300 KiB picture is kept");
  check(kept(payload(png, 300 * 1024 + 1)) && kept(payload(png, 300 * 1024 + 2)), "and so is a padded one");
  check(kept(payload(png, caps.maxBytes)), "a picture at maxBytes is kept");
  check(!kept(payload(png, caps.maxBytes + 1)), "one byte past maxBytes is dropped");
  check(kept(payload(webm, caps.maxClipBytes)), "a clip at maxClipBytes is kept");
  check(!kept(payload(webm, caps.maxClipBytes + 1)), "one byte past maxClipBytes is dropped");
  QString bad = payload(png, 300 * 1024);
  bad[bad.size() / 2] = QLatin1Char('*');
  check(!kept(bad), "a character outside the alphabet deep in the payload drops it");
  check(!kept(payload(png, 300 * 1024) + QStringLiteral("====")) && !kept(payload(png, 300 * 1024 + 1).chopped(1)),
        "and so does padding that is not the payload's own");
  const QJsonValue url = QStringLiteral("data:image/png;base64,") + payload(png, caps.maxBytes);
  const std::optional<ChatImage> fromUrl = replyImageOfUrl(url);
  check(fromUrl && fromUrl->mediaType == QLatin1String("image/png") && fromUrl->data.size() == url.toString().size() - 22,
        "a data: URL at maxBytes is kept whole");
}
