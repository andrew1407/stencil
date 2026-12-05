#include "PairResponder.hpp"
#include "PairConfig.hpp"
#include "PairFrames.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringDecoder>
#include <cctype>

namespace stencil::net::pair {

  PairResponse errorResponse(int status, const QString& code, const QString& message) {
    return {status, {{"content-type", "application/json"}},
            QJsonDocument(QJsonObject{{"code", code}, {"message", message}}).toJson(QJsonDocument::Compact)};
  }

  namespace {
    PairResponse json(int status, const QJsonObject& obj, QJsonObject headers = {}) {
      headers.insert("content-type", QStringLiteral("application/json"));
      return {status, headers, QJsonDocument(obj).toJson(QJsonDocument::Compact)};
    }
    constexpr auto err = errorResponse;
    PairResponse empty(int status, const QJsonObject& headers = {}) { return {status, headers, QByteArray()}; }
    PairResponse notFound() { return err(404, QStringLiteral("notFound"), QStringLiteral("not found")); }
    // A guests' cap passed: the server's own answer when its storage quota is spent.
    PairResponse full() { return err(507, QStringLiteral("internal"), QStringLiteral("the host's pairing storage is full")); }
    PairResponse badJson() { return err(400, QStringLiteral("badRequest"), QStringLiteral("invalid JSON body")); }
    // The server's own refusals: a create names no picture (service.ErrImageRequired), and a path's `%`
    // is no escape, which net/http answers 400 before any route.
    PairResponse badEscape() {
      return err(400, QStringLiteral("badRequest"), QStringLiteral("a % in the path is not followed by two hex digits"));
    }
    PairResponse badFields() {
      return err(400, QStringLiteral("badRequest"), QStringLiteral("a field has the wrong type, or the record is over caps.maxRecordBytes"));
    }

    bool etagMatches(const QString& header, const QString& etag) {
      for (QString t : header.split(',')) {
        t = t.trimmed();
        if (t.startsWith(QLatin1String("W/"))) t = t.mid(2);
        if (t == etag || t == QLatin1String("*")) return true;
      }
      return false;
    }

    bool malformedEscape(const QString& path) {
      static const QRegularExpression re(QStringLiteral("%(?![0-9a-fA-F]{2})"));
      return re.match(path).hasMatch();
    }

    // One segment percent-decoded as decodeURIComponent decodes it: a stray `%` or bad UTF-8 fails.
    bool decodeSegment(const QString& raw, QString& out) {
      const QByteArray in = raw.toUtf8();
      QByteArray bytes;
      for (qsizetype i = 0; i < in.size(); ++i) {
        if (in[i] != '%') { bytes += in[i]; continue; }
        if (i + 2 >= in.size() || !std::isxdigit(uchar(in[i + 1])) || !std::isxdigit(uchar(in[i + 2]))) return false;
        bytes += char(in.mid(i + 1, 2).toInt(nullptr, 16));
        i += 2;
      }
      QStringDecoder utf8(QStringDecoder::Utf8);
      out = utf8.decode(bytes);
      return !utf8.hasError();
    }

    // Whether `tokens` holds `t`, every one compared in full as the secret is: no early exit on a differing byte.
    bool holdsToken(const QStringList& tokens, const QString& t) {
      bool hit = false;
      for (const QString& h : tokens) {
        int diff = int(h.size() ^ t.size());
        for (qsizetype i = 0; i < h.size(); ++i) diff |= h[i].unicode() ^ (i < t.size() ? t[i].unicode() : 0);
        hit = (diff == 0) | hit;
      }
      return hit;
    }

    // A decoded '/' or a dot segment never names a route.
    bool segments(const QString& path, QStringList& parts) {
      const QStringList raw = path.split('/').mid(1);
      for (const QString& r : raw) {
        QString p;
        if (!decodeSegment(r, p) || p.contains('/') || p == QLatin1String("..") || p == QLatin1String(".")) return false;
        parts << p;
      }
      return true;
    }

    PairResponse projectsRoute(PairHostStore& store, const PairRequest& req, bool guest) {
      if (req.method == QLatin1String("GET")) return json(200, QJsonObject{{"projects", store.list()}});
      if (req.method != QLatin1String("POST")) return notFound();
      QJsonObject body;
      if (!parseObject(req.body, body, store.caps().maxJsonDepth)) return badJson();
      QJsonObject record;
      const QString why = store.create(body, guest, record);
      if (why == QLatin1String("bad")) return badFields();
      return why.isEmpty() ? json(201, record) : full();
    }

    PairResponse projectRoute(PairHostStore& store, const QString& id, const PairRequest& req, bool guest) {
      if (req.method == QLatin1String("GET")) {
        QJsonObject project;
        QJsonValue layout;
        if (!store.get(id, project, layout)) return notFound();
        const QString etag = QStringLiteral("\"v%1\"").arg(qint64(project.value("version").toDouble()));
        const QString ifNoneMatch = req.headers.value("if-none-match").toString();
        if (!ifNoneMatch.isEmpty() && etagMatches(ifNoneMatch, etag)) return empty(304, {{"etag", etag}});
        QJsonObject out{{"project", project}};
        if (!layout.isNull() && !layout.isUndefined()) out.insert("layout", layout);
        return json(200, out, {{"etag", etag}});
      }
      if (req.method == QLatin1String("DELETE"))
        return store.has(id) ? err(403, QStringLiteral("forbidden"), QStringLiteral("a paired guest cannot delete the host's project"))
                             : notFound();
      if (req.method != QLatin1String("PUT")) return notFound();
      QJsonObject body, record;
      if (!parseObject(req.body, body, store.caps().maxJsonDepth)) return badJson();
      const QString why = store.update(id, body, record, guest);
      if (why == QLatin1String("full")) return full();
      if (why == QLatin1String("bad")) return badFields();
      if (why == QLatin1String("notFound")) return notFound();
      if (why == QLatin1String("conflict")) return err(409, QStringLiteral("conflict"), QStringLiteral("stale version"));
      return json(200, record);
    }

  }  // namespace

  bool viewerMay(const QString& method, const QString& path) {
    QStringList parts;
    return method == QLatin1String("GET") || (method == QLatin1String("POST") && segments(path, parts) &&
                                              (parts == QStringList{"auth", "token"} || parts == QStringList{"pair", "chat"}));
  }

  QString randomPairToken() {
    return config().tokenPrefix + QString::fromLatin1(randomBytes(config().tokenRandomBytes).toHex());
  }

  PairResponse respond(PairHostStore& store, QStringList& tokens, const PairRequest& req, bool guest, bool viewer, const PairChatHook* chat,
                       const PairRemoved& removed) {
    if (malformedEscape(req.path)) return badEscape();
    QStringList parts;
    if (!segments(req.path, parts)) return notFound();
    const QString& m = req.method;
    if (m == QLatin1String("POST") && parts == QStringList{"auth", "token"}) {
      const QString token = randomPairToken();
      tokens << token;
      while (tokens.size() > config().tokenMaxPerLink) tokens.removeFirst();
      return json(200, QJsonObject{{"token", token}, {"expiresAt", 0}});
    }
    static const QRegularExpression bearerRe(QStringLiteral("^Bearer (.+)$"));
    const QRegularExpressionMatch bearer = bearerRe.match(req.headers.value("authorization").toString());
    if (!bearer.hasMatch() || !holdsToken(tokens, bearer.captured(1)))
      return err(401, QStringLiteral("unauthorized"), QStringLiteral("missing or invalid token"));
    // §6c: the shared chat takes a viewer's question too (§6b's one write).
    if (m == QLatin1String("POST") && parts == QStringList{"pair", "chat"}) return chatRoute(req, chat, store.caps());
    // §6b: a viewer reads; any other request is refused before its route and before any charge.
    if (viewer && guest && m != QLatin1String("GET"))
      return err(403, QStringLiteral("forbidden"), QStringLiteral("this guest may view, not edit"));
    if (m == QLatin1String("GET") && parts.size() == 4 && parts.mid(0, 3) == QStringList{"pair", "chat", "images"})
      return chatImageRoute(parts[3], chat);
    if (parts.size() == 2 && parts[0] == QLatin1String("llm")) {
      if (m == QLatin1String("GET") && parts[1] == QLatin1String("info")) return json(200, QJsonObject{{"enabled", false}});
      if (m == QLatin1String("POST") && parts[1] == QLatin1String("chat"))
        return err(503, QStringLiteral("llmDisabled"), QStringLiteral("a paired host proxies no assistant"));
      return notFound();
    }
    if (parts.isEmpty() || parts[0] != QLatin1String("projects")) return notFound();
    if (parts.size() == 1) return projectsRoute(store, req, guest);
    if (parts.size() == 2) return projectRoute(store, parts[1], req, guest);
    if (parts.size() == 4 && parts[2] == QLatin1String("files")) return fileRoute(store, parts[1], parts[3], req, guest, removed);
    return notFound();
  }

}  // namespace stencil::net::pair
