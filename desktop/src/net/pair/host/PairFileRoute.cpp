// The file routes (contracts/pair/pair-contract.md §6, §6a): a project's stored files read, given and
// removed, each guest write charged to the guests' caps. Browser twin: browser/js/net/pair/host/responder.js.
#include "PairResponder.hpp"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrlQuery>

namespace stencil::net::pair {

  namespace {
    constexpr auto err = errorResponse;
    PairResponse empty(int status, const QJsonObject& headers = {}) { return {status, headers, QByteArray()}; }
    PairResponse notFound() { return err(404, QStringLiteral("notFound"), QStringLiteral("not found")); }
    PairResponse full() { return err(507, QStringLiteral("internal"), QStringLiteral("the host's pairing storage is full")); }
    PairResponse json(int status, const QJsonObject& obj) {
      return {status, {{"content-type", "application/json"}}, QJsonDocument(obj).toJson(QJsonDocument::Compact)};
    }

    // 0 for an absent or empty value; `error` set for one that is not an integer within 0..caps.maxRecordSide.
    int side(const QUrlQuery& q, const QString& name, int max, QString& error) {
      const QString raw = q.queryItemValue(name, QUrl::FullyDecoded);
      if (raw.isEmpty()) return 0;
      static const QRegularExpression integer(QStringLiteral("^-?\\d+$"));
      if (!integer.match(raw).hasMatch()) error = name + QStringLiteral(" must be an integer");
      const double n = raw.toDouble();
      if (error.isEmpty() && (n < 0 || n > max)) error = QStringLiteral("%1 must be within 0..%2").arg(name).arg(max);
      return error.isEmpty() ? int(n) : 0;
    }
  }  // namespace

  PairResponse fileRoute(PairHostStore& store, const QString& id, const QString& kind, const PairRequest& req, bool guest,
                         const PairRemoved& removed) {
    const QString& m = req.method;
    if (m != QLatin1String("GET") && m != QLatin1String("POST") && m != QLatin1String("DELETE")) return notFound();
    if (!isFileKind(kind)) return err(400, QStringLiteral("badRequest"), QStringLiteral("unknown file kind"));
    if (m == QLatin1String("GET")) {
      PairFile f;
      if (!store.getFile(id, kind, f).isEmpty()) return notFound();
      return {200, {{"content-type", contentTypeForExt(f.ext)}, {"x-content-type-options", "nosniff"}}, f.bytes};
    }
    if (m == QLatin1String("DELETE")) {
      if (!isFilestoreOnlyKind(kind)) return err(400, QStringLiteral("badRequest"), kind + QStringLiteral(" goes with the project"));
      if (guest && kind == QLatin1String("video") && store.has(id))
        return err(403, QStringLiteral("forbidden"), QStringLiteral("only the host removes a project's video"));
      PairFile held;
      const bool had = store.getFile(id, kind, held).isEmpty();
      if (!store.deleteFile(id, kind).isEmpty()) return notFound();
      if (had && guest && removed) removed(id, kind);
      return empty(204);
    }
    // A guest gives a project its first picture (its create claims `hasImage`) and its first
    // video; replacing a stored one is the host's alone (§6a).
    PairFile stored;
    const bool video = kind == QLatin1String("video");
    if (guest && (video || kind == QLatin1String("original")) && store.getFile(id, kind, stored).isEmpty())
      return err(403, QStringLiteral("forbidden"),
                 video ? QStringLiteral("only the host replaces a project's video")
                       : QStringLiteral("only the host replaces a project's image"));
    const QUrlQuery q(QString(req.query).replace('+', QLatin1String("%20")));
    QString bad;
    const int max = store.caps().maxRecordSide;
    const int w = side(q, QStringLiteral("w"), max, bad);
    const int h = bad.isEmpty() ? side(q, QStringLiteral("h"), max, bad) : 0;
    if (!bad.isEmpty()) return err(400, QStringLiteral("badRequest"), bad);
    QString ext = q.queryItemValue(QStringLiteral("ext"), QUrl::FullyDecoded).trimmed().toLower();
    if (ext.isEmpty()) ext = QStringLiteral("png");
    if (ext.startsWith('.')) ext = ext.mid(1);
    static const QRegularExpression extWord(QStringLiteral("^[0-9a-z]{1,8}$"));   // the server's filestore word
    if (!extWord.match(ext).hasMatch()) return err(400, QStringLiteral("badRequest"), QStringLiteral("an ext is 1–8 of 0-9 a-z"));
    QJsonObject written;
    const QString why = store.putFile(id, kind, req.body, ext, w, h, written, guest);
    if (why == QLatin1String("full")) return full();
    return why.isEmpty() ? json(201, written) : notFound();
  }

  QString contentTypeForExt(const QString& ext) {
    static const QHash<QString, QString> served = [] {
      QHash<QString, QString> types{{QStringLiteral("json"), QStringLiteral("application/json")}};
      QFile f(QStringLiteral(":/config/mediaTypes.json"));
      const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
      const QJsonObject overrides = o.value("mimeOverrides").toObject();
      for (const QJsonValue& v : o.value("surfaces").toObject().value("server").toObject().value("image").toArray()) {
        const QString e = v.toString();
        types.insert(e, overrides.value(e).toString(QStringLiteral("image/") + e));
      }
      return types;
    }();
    QString key = ext.toLower();
    if (key.startsWith('.')) key = key.mid(1);
    return served.value(key, QStringLiteral("application/octet-stream"));
  }

}  // namespace stencil::net::pair
