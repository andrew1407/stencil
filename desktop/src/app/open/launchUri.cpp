#include "launchUri.hpp"
#include "launchUriGrammar.hpp"
#include "launchOptions.hpp"
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringList>
#include <cctype>
#include <cmath>

namespace stencil::gui::launchUri {

  namespace {
    const QStringList UNSAFE_KEYS = {"__proto__", "constructor", "prototype"};

    struct Pair { QString key, value; };

    // application/x-www-form-urlencoded: `+` is a space, then a `%` and two hex digits decode;
    // any other `%` stays literal.
    QString formDecode(const QString& raw) {
      const QByteArray in = raw.toUtf8();
      QByteArray out;
      for (qsizetype i = 0; i < in.size(); ++i) {
        const bool escape = in[i] == '%' && i + 2 < in.size() && std::isxdigit(uchar(in[i + 1])) && std::isxdigit(uchar(in[i + 2]));
        if (escape) { out += char(QByteArray(in.constData() + i + 1, 2).toInt(nullptr, 16)); i += 2; }
        else out += in[i] == '+' ? ' ' : in[i];
      }
      return QString::fromUtf8(out);
    }
    // `mainColor`, `main_color` and `main-color` are one key.
    QString kebab(const QString& k) {
      static const QRegularExpression camelHump("([a-z0-9])([A-Z])");
      static const QRegularExpression edgeDashes("^-+|-+$");
      QString t = k.trimmed().replace(QLatin1Char('_'), QLatin1Char('-'));
      t.replace(camelHump, "\\1-\\2");
      return t.toLower().remove(edgeDashes);
    }
    QString camel(const QString& k) {
      QString out;
      for (int i = 0; i < k.size(); ++i) {
        const QChar next = i + 1 < k.size() ? k[i + 1] : QChar();
        if (k[i] == '-' && (next.isLower() || next.isDigit())) { out += next.toUpper(); ++i; }
        else out += k[i];
      }
      return out;
    }
    void pairsOf(const QString& raw, QList<Pair>& out) {
      for (const QString& part : raw.split('&', Qt::SkipEmptyParts)) {
        const int at = part.indexOf('=');
        const QString k = at < 0 ? part : part.left(at);
        const QString v = at < 0 ? QString() : part.mid(at + 1);
        out.append({kebab(formDecode(k)), formDecode(v)});
      }
    }
    std::optional<QString> text(const std::optional<QString>& v) {
      if (!v) return std::nullopt;
      const QString t = v->trimmed();
      return t.isEmpty() ? std::nullopt : std::optional<QString>(t);
    }
    // JS `Number(v)` of a present, non-empty value: a finite number, else `fallback`.
    std::optional<double> numberOr(const std::optional<QString>& v, std::optional<double> fallback) {
      if (!v || v->isEmpty()) return fallback;
      const double n = jsNumber(*v);
      return std::isfinite(n) ? std::optional<double>(n) : fallback;
    }
    std::optional<double> sizeOr(const std::optional<QString>& v) {
      const auto n = numberOr(v, std::nullopt);
      return n && *n > 0 ? n : std::nullopt;
    }
    bool isHttp(const QString& s) { return s.startsWith("http://", Qt::CaseInsensitive) || s.startsWith("https://", Qt::CaseInsensitive); }
    // A bare flag, a 1 or a true word is on.
    bool flag(const QString& v) {
      const QString s = v.trimmed().toLower();
      return s.isEmpty() || s == "1" || grammar().trueWords.contains(s);
    }
    // Booleans by word, numbers by shape, the rest as typed.
    QJsonValue coerce(const QString& v) {
      const QString s = v.trimmed(), low = s.toLower();
      if (grammar().trueWords.contains(low)) return true;
      if (grammar().falseWords.contains(low)) return false;
      static const QRegularExpression number("^-?\\d+(\\.\\d+)?$");
      if (number.match(s).hasMatch()) return s.toDouble();
      return v;
    }
    // `host[:port]/projects/<ref>` names the server too; `server=` supplies a missing one. An
    // http(s) URL ending `.stencil` is a project file to fetch instead.
    std::optional<Picture> projectPicture(const QString& locator, const std::optional<QString>& server) {
      if (isHttp(locator) && locator.endsWith(".stencil", Qt::CaseInsensitive)) return ProjectFilePicture{locator};
      const int at = locator.indexOf("/projects/");
      static const QRegularExpression slashes("/+$");
      const QString origin = (at < 0 ? QString() : locator.left(at)).remove(slashes);
      const QString ref = QString(at < 0 ? locator : locator.mid(at + static_cast<int>(qstrlen("/projects/")))).remove(slashes);
      if (ref.isEmpty()) return std::nullopt;
      return ProjectPicture{origin.isEmpty() ? server : std::optional<QString>(origin), ref};
    }
    std::optional<QJsonObject> jsonObject(const QString& s) {
      const QJsonDocument doc = QJsonDocument::fromJson(s.toUtf8());
      return doc.isObject() ? std::optional<QJsonObject>(doc.object()) : std::nullopt;
    }

    // The grammar keys a query kept, canonical-named, in order; `first` is the first value under one.
    struct Kept { QString canonical, value; };
    struct KeptKeys {
      QList<Kept> kept;
      std::optional<QString> first(const char* key) const {
        for (const Kept& k : kept) if (k.canonical == QLatin1String(key)) return k.value;
        return std::nullopt;
      }
    };
    void warn(LaunchUri& q, WarningCode code, const char* key) { q.warnings.push_back({code, QLatin1String(key)}); }

    // server+id, else a project locator, else a source URL, else a blank page.
    void readPicture(LaunchUri& q, const KeptKeys& k) {
      const auto server = text(k.first("server")), id = text(k.first("id"));
      if (server && id) {
        q.picture = ServerPicture{*server, *id, *numberOr(k.first("version"), 0.0)};
      } else if (const auto locator = text(k.first("project"))) {
        q.picture = projectPicture(*locator, server);
        if (!q.picture) warn(q, WarningCode::BAD_VALUE, "project");
      } else if (const auto src = text(k.first("source"))) {
        if (isHttp(*src) || src->startsWith("data:", Qt::CaseInsensitive)) {
          q.picture = SourcePicture{*src, numberOr(k.first("frame"), std::nullopt)};
        } else warn(q, WarningCode::BAD_VALUE, "source");
      } else if (k.first("blank")) {
        q.picture = BlankPicture{text(k.first("blank")).value_or("#ffffff"), sizeOr(k.first("width")), sizeOr(k.first("height"))};
      }
    }

    // Inline JSON (`layout-raw`, or a `layout` starting `{`) or an http(s) layout URL.
    void readLayout(LaunchUri& q, const KeptKeys& k) {
      if (const auto raw = text(k.first("layout-raw"))) {
        if (const auto data = jsonObject(*raw)) q.layout = Layout{QString(), data}; else warn(q, WarningCode::BAD_JSON, "layout-raw");
      } else if (const auto layout = text(k.first("layout"))) {
        if (layout->startsWith('{')) {
          if (const auto data = jsonObject(*layout)) q.layout = Layout{QString(), data}; else warn(q, WarningCode::BAD_JSON, "layout");
        } else if (isHttp(*layout)) q.layout = Layout{*layout, std::nullopt};
        else warn(q, WarningCode::BAD_VALUE, "layout");
      }
    }

    // Each `connect` takes the `token` at its own position.
    void readConnect(LaunchUri& q, const KeptKeys& k) {
      QStringList tokens;
      for (const Kept& each : k.kept) if (each.canonical == "token") tokens << each.value;
      int n = 0;
      for (const Kept& each : k.kept) {
        if (each.canonical != "connect") continue;
        const QString token = n < tokens.size() ? tokens[n] : QString();
        ++n;
        if (const auto url = text(each.value)) q.connect.push_back({*url, token});
      }
    }
  }  // namespace

  bool isLaunchQueryHash(const QString& hash) {
    return hash.startsWith('#') && hash.contains('=') && !hash.startsWith("#stencil=") &&
           !hash.startsWith("#stencil-desktop=");
  }

  std::optional<LaunchUri> parseParts(const QString& search, const QString& hash) {
    QList<Pair> pairs;
    pairsOf(search.startsWith('?') ? search.mid(1) : search, pairs);
    const bool fromHash = isLaunchQueryHash(hash);
    const int queryLen = pairs.size();
    if (fromHash) pairsOf(hash.mid(1), pairs);
    bool any = false;
    for (const Pair& p : pairs) any = any || p.key != "open";
    if (!any) return std::nullopt;

    LaunchUri q;
    q.fromHash = fromHash;
    KeptKeys k;
    const Grammar& g = grammar();
    for (int i = 0; i < pairs.size(); ++i) {
      const Pair& p = pairs[i];
      if (!g.canonical.contains(p.key)) {
        const QString key = camel(p.key);
        if (!key.isEmpty() && !UNSAFE_KEYS.contains(key) && !q.settings.contains(key)) q.settings.insert(key, coerce(p.value));
        continue;
      }
      const QString canonical = g.canonical.value(p.key);
      if (g.secret.contains(canonical) && i < queryLen) { q.warnings.push_back({WarningCode::SECRET_IN_QUERY, canonical}); continue; }
      k.kept.append({canonical, p.value});
    }
    readPicture(q, k);
    q.name = text(k.first("name"));
    readLayout(q, k);
    if (const auto v = k.first("incognito")) q.incognito = flag(*v);
    const QString script = k.first("script").value_or(QString());
    if (script.size() > launchScriptMaxChars()) warn(q, WarningCode::BAD_VALUE, "script"); else q.script = script;
    if (const auto t = k.first("theme")) {
      const QString word = t->trimmed().toLower();
      if (g.themes.contains(word)) q.theme = g.themes.value(word); else warn(q, WarningCode::BAD_VALUE, "theme");
    }
    if (const auto mc = text(k.first("main-color"))) q.settings.insert("mainTheme", *mc);
    q.description = text(k.first("description"));
    q.keywords = text(k.first("keywords"));
    q.color = text(k.first("project-color"));
    q.expire = text(k.first("expire"));
    q.llm.provider = text(k.first("llm-provider"));
    q.llm.model = text(k.first("llm-model"));
    q.llm.baseUrl = text(k.first("llm-base-url"));
    q.llm.serverUrl = text(k.first("llm-server-url"));
    q.llm.apiKey = text(k.first("llm-api-key"));
    if (const auto c = k.first("chat")) q.chatOpen = flag(*c) || c->trimmed().toLower() == "open";
    if (const auto d = k.first("chat-dock")) {
      const QString dock = d->trimmed().toLower();
      if (g.docks.contains(dock)) q.chatDock = dock; else warn(q, WarningCode::BAD_VALUE, "chat-dock");
    }
    readConnect(q, k);
    q.opensSession = q.picture.has_value() || q.incognito || !q.script.isEmpty();
    return q;
  }

  std::optional<LaunchUri> parse(const QUrl& url) {
    const QString scheme = url.scheme().toLower();
    if (scheme != "http" && scheme != "https" && scheme != "stencil") return std::nullopt;
    const QString search = url.hasQuery() ? QStringLiteral("?") + url.query(QUrl::FullyEncoded) : QString();
    const QString hash = url.hasFragment() ? QStringLiteral("#") + url.fragment(QUrl::FullyEncoded) : QString();
    return parseParts(search, hash);
  }

}  // namespace stencil::gui::launchUri
