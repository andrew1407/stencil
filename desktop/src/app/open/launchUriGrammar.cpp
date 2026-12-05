#include "launchUriGrammar.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace stencil::gui::launchUri {

  const Grammar& grammar() {
    static const Grammar g = [] {
      Grammar out;
      QFile f(QStringLiteral(":/config/launchQuery.json"));
      if (!f.open(QIODevice::ReadOnly)) return out;
      const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
      const QJsonObject keys = root.value("keys").toObject();
      for (auto it = keys.begin(); it != keys.end(); ++it)
        for (const QJsonValue& w : it.value().toArray()) out.canonical.insert(w.toString(), it.key());
      const auto list = [&](const char* key) {
        QStringList l;
        for (const QJsonValue& v : root.value(QLatin1String(key)).toArray()) l << v.toString();
        return l;
      };
      out.secret = list("secretKeys");
      out.docks = list("chatDocks");
      out.trueWords = list("trueWords");
      out.falseWords = list("falseWords");
      const QJsonObject themes = root.value("themeWords").toObject();
      for (auto it = themes.begin(); it != themes.end(); ++it) out.themes.insert(it.key(), it.value().toString());
      return out;
    }();
    return g;
  }

  double jsNumber(const QString& v) {
    const QString s = v.trimmed();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (s.isEmpty()) return 0;
    const bool sign = s[0] == '+' || s[0] == '-';
    if (s.mid(sign ? 1 : 0) == "Infinity") return s[0] == '-' ? -INFINITY : INFINITY;
    static const QRegularExpression radixed("^0([xXoObB])(.+)$");
    if (const auto m = radixed.match(s); m.hasMatch()) {
      const QChar r = m.captured(1)[0].toLower();
      const int base = r == 'x' ? 16 : r == 'o' ? 8 : 2;
      double n = 0;
      for (const QChar c : m.captured(2)) {
        const char16_t u = c.toLower().unicode();
        const int d = u >= '0' && u <= '9' ? u - '0' : u >= 'a' && u <= 'f' ? u - 'a' + 10 : base;
        if (d >= base) return nan;
        n = n * base + d;
      }
      return n;
    }
    static const QRegularExpression decimal("^[+-]?([0-9]+\\.?[0-9]*|\\.[0-9]+)([eE][+-]?[0-9]+)?$");
    if (!decimal.match(s).hasMatch()) return nan;
    return std::strtod(s.toLatin1().constData(), nullptr);
  }

}  // namespace stencil::gui::launchUri
