#pragma once
// The pairing corpus suite's sections, one TU each behind this header, called in this order from
// main(): the four walkers of common/fixtures/pair/ (_schema.md says how each is read) and the
// pair address. Shared here: hex, the caps a case overrides, and the routes matcher.
#include "PairConfig.hpp"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include "../../support/check.hpp"
#include "../../support/fixtureCorpus.hpp"

namespace paircorpus {

  inline QByteArray hex(const QJsonValue& v) { return QByteArray::fromHex(v.toString().toLatin1()); }

  inline QJsonObject corpus(const char* name) {
    bool ok = false;
    const QJsonDocument doc = readJsonFile(corpusPath(name), &ok);
    check(ok, qPrintable(QStringLiteral("%1 loads").arg(QLatin1String(name))));
    return doc.object();
  }

  inline stencil::net::pair::Caps capsWith(const QJsonObject& o) {
    stencil::net::pair::Caps c = stencil::net::pair::config().caps;
    const auto take = [&o](const char* k, qint64 now) { return o.contains(k) ? qint64(o.value(k).toDouble()) : now; };
    c.maxFrameBytes = take("maxFrameBytes", c.maxFrameBytes);
    c.maxJsonDepth = int(take("maxJsonDepth", c.maxJsonDepth));
    c.maxJsonValues = take("maxJsonValues", c.maxJsonValues);
    c.maxRecordSide = int(take("maxRecordSide", c.maxRecordSide));
    c.maxChatPendingPerGuest = int(take("maxChatPendingPerGuest", c.maxChatPendingPerGuest));
    c.maxChatImageSide = int(take("maxChatImageSide", c.maxChatImageSide));
    c.maxChatImagePixels = take("maxChatImagePixels", c.maxChatImagePixels);
    c.maxJsonBytes = take("maxJsonBytes", c.maxJsonBytes);
    c.maxHeadBytes = take("maxHeadBytes", c.maxHeadBytes);
    c.maxBodyBytes = take("maxBodyBytes", c.maxBodyBytes);
    c.maxStreams = int(take("maxStreams", c.maxStreams));
    c.maxGuestProjects = int(take("maxGuestProjects", c.maxGuestProjects));
    c.maxGuestBytes = take("maxGuestBytes", c.maxGuestBytes);
    c.maxRecordBytes = take("maxRecordBytes", c.maxRecordBytes);
    c.maxChatChars = int(take("maxChatChars", c.maxChatChars));
    c.maxChatPending = int(take("maxChatPending", c.maxChatPending));
    c.maxChatImages = int(take("maxChatImages", c.maxChatImages));
    c.maxChatImageBytes = take("maxChatImageBytes", c.maxChatImageBytes);
    c.maxChatImageStore = take("maxChatImageStore", c.maxChatImageStore);
    return c;
  }

  // routes.json's partial match: `$absent`, `$string`, `$number`, `$token`, objects by the keys
  // named, arrays element for element and in length.
  inline bool matches(const QJsonValue& got, bool present, const QJsonValue& want) {
    if (want.isString()) {
      const QString w = want.toString();
      if (w == QLatin1String("$absent")) return !present;
      if (w == QLatin1String("$string")) return present && got.isString();
      if (w == QLatin1String("$number")) return present && got.isDouble();
      if (w == QLatin1String("$token"))
        return got.isString() && got.toString().startsWith(stencil::net::pair::config().tokenPrefix);
    }
    if (!present) return false;
    if (want.isObject()) {
      if (!got.isObject()) return false;
      const QJsonObject g = got.toObject(), w = want.toObject();
      for (auto it = w.begin(); it != w.end(); ++it)
        if (!matches(g.value(it.key()), g.contains(it.key()), it.value())) return false;
      return true;
    }
    if (want.isArray()) {
      const QJsonArray g = got.toArray(), w = want.toArray();
      if (!got.isArray() || g.size() != w.size()) return false;
      for (qsizetype i = 0; i < w.size(); ++i)
        if (!matches(g.at(i), true, w.at(i))) return false;
      return true;
    }
    return got == want;
  }

  void walkFrames();
  void walkReceive();
  void walkCodes();
  void walkRoutes();
  void walkHello();
  void checkAddress();
  void checkCharges();
  void checkChatBusyFirst();   // a full chat queue answers before the body is parsed

}  // namespace paircorpus
