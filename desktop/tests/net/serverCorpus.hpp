#pragma once
// The shared server corpus (common/fixtures/server/, its _schema.md) as a RequestTransport: each step's
// request is held to what ServerClient built, then answered with the step's response.
#include "ServerClient.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUrlQuery>
#include <cstdio>
#include <memory>

#include "../support/check.hpp"
#include "../support/fixtureCorpus.hpp"

namespace stencil::test {

  inline const QJsonObject& exchanges() {
    static const QJsonObject doc = readJsonFile(corpusPath("server/exchanges.json")).object();
    return doc;
  }

  inline const QString BASE = QStringLiteral("http://corpus.test");

  inline QJsonObject caseNamed(const QString& name) {
    for (const QJsonValue& c : exchanges().value("cases").toArray())
      if (c.toObject().value("name").toString() == name) return c.toObject();
    std::printf("  no exchange case %s\n", qPrintable(name));
    return {};
  }

  inline QJsonObject requestOf(const QString& name) {
    return caseNamed(name).value("steps").toArray().at(0).toObject().value("request").toObject();
  }

  inline QJsonObject answerOf(const QString& name) {
    return caseNamed(name).value("steps").toArray().at(0).toObject().value("response").toObject();
  }

  struct CorpusTransport : net::RequestTransport {
    QList<QJsonObject> steps;
    int mismatches = 0;

    explicit CorpusTransport(const QStringList& names) {
      for (const QString& n : names)
        for (const QJsonValue& s : caseNamed(n).value("steps").toArray()) steps << s.toObject();
    }

    void miss(const QString& what) {
      std::printf("  mismatch: %s\n", qPrintable(what));
      ++mismatches;
    }

    void send(const net::TransportRequest& req, std::function<void(net::TransportReply)> done) override {
      if (steps.isEmpty()) {
        miss("unexpected " + QString::fromLatin1(req.method) + " " + req.url.toString());
        return done({500, {}, {}});
      }
      const QJsonObject step = steps.takeFirst();
      const QJsonObject r = step.value("request").toObject();
      const QJsonObject a = step.value("response").toObject();
      const QString at = r.value("method").toString() + " " + r.value("path").toString();
      if (QString::fromLatin1(req.method) != r.value("method").toString()) miss(at + ": method " + req.method);
      if (req.url.toString(QUrl::RemoveQuery | QUrl::FullyEncoded) != BASE + r.value("path").toString())
        miss(at + ": url " + req.url.toString());
      QJsonObject query;
      for (const auto& [k, v] : QUrlQuery(req.url).queryItems(QUrl::FullyDecoded)) query.insert(k, v);
      if (query != r.value("query").toObject()) miss(at + ": query " + req.url.query());
      const QString auth = r.value("auth").toString("token");
      const QString bearer = auth == "admin" ? exchanges().value("admin").toString()
                             : auth == "wrong" ? QStringLiteral("tok-wrong")
                                               : exchanges().value("token").toString();
      if (auth != "none" && req.bearer != bearer) miss(at + ": bearer " + req.bearer);
      const QString inm = r.value("headers").toObject().value("if-none-match").toString();
      if (QString::fromLatin1(req.ifNoneMatch) != inm) miss(at + ": if-none-match " + req.ifNoneMatch);
      if (r.contains("json")) {
        if (QJsonDocument::fromJson(req.body).object() != r.value("json").toObject())
          miss(at + ": body " + QString::fromUtf8(req.body));
      } else if (req.body.toHex() != r.value("bodyHex").toString().toLatin1()) {
        miss(at + ": body " + req.body.toHex());
      }
      const QByteArray body = a.contains("json")
                                  ? QJsonDocument(a.value("json").toObject()).toJson(QJsonDocument::Compact)
                                  : QByteArray::fromHex(a.value("bodyHex").toString().toLatin1());
      done({a.value("status").toInt(), body, {}});
    }
  };

  // A client over the corpus steps of `names`; `connected` first proves the corpus session token.
  struct CorpusClient {
    CorpusTransport* wire;
    std::unique_ptr<net::ServerClient> client;
    explicit CorpusClient(const QStringList& names, bool connected = true) {
      auto t = std::make_unique<CorpusTransport>(connected ? QStringList{"session"} + names : names);
      wire = t.get();
      client = std::make_unique<net::ServerClient>(BASE, std::move(t));
      if (connected) client->connectAsync(exchanges().value("token").toString(), [](bool) {});
    }
    void finish(const char* what) {
      check(wire->steps.isEmpty() && wire->mismatches == 0, what);
    }
  };

  // Every field a corpus record holds reads back on the desktop's own record.
  inline bool sameRecord(const QJsonObject& w, const net::ServerProject& p) {
    QStringList kws;
    for (const QJsonValue& k : w.value("keywords").toArray()) kws << k.toString();
    return p.id == w.value("id").toString() && p.name == w.value("name").toString() &&
           p.color == w.value("color").toString() && p.description == w.value("description").toString() &&
           p.keywords == kws && p.blankColor == w.value("blankColor").toString() &&
           p.hasImage == w.value("hasImage").toBool() && p.imageW == w.value("imageW").toInt() &&
           p.imageH == w.value("imageH").toInt() && p.source == w.value("source").toString() &&
           p.resource == w.value("resource").toString() &&
           p.expiresAt == qint64(w.value("expiresAt").toDouble()) && p.version == qint64(w.value("version").toDouble()) &&
           p.originalHash == w.value("originalHash").toString() && p.serverUrl == BASE;
  }

}  // namespace stencil::test
