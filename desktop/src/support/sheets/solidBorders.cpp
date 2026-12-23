#include "solidBorders.hpp"
#include "../look/lookDress.hpp"

#include <QGuiApplication>
#include <QPalette>

#include <QHash>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <optional>
#include <vector>

namespace stencil::support {

  namespace {
    // rgb()/rgba() (alpha 0..255, a fraction, or a percentage), #rgb/#rrggbb/#aarrggbb, or `transparent`.
    const QRegularExpression& colorRe() {
      static const QRegularExpression re(QStringLiteral(
          R"(rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*(?:,\s*([\d.]+)(%?)\s*)?\)|#[0-9a-fA-F]{3,8}\b|\btransparent\b)"));
      return re;
    }

    QColor colorOf(const QRegularExpressionMatch& m) {
      const QString all = m.captured(0);
      if (all == QLatin1String("transparent")) return QColor(0, 0, 0, 0);
      if (all.startsWith(QLatin1Char('#'))) return QColor(all);   // #AARRGGBB reads its alpha first, as QSS does
      const auto channel = [&](int i) { return std::clamp(m.captured(i).toInt(), 0, 255); };
      QColor c(channel(1), channel(2), channel(3));
      const QString a = m.captured(4);
      if (!a.isEmpty()) {
        const double v = a.toDouble();
        const double f = !m.captured(5).isEmpty() ? v / 100 : a.contains(QLatin1Char('.')) ? v : v / 255;
        c.setAlphaF(std::clamp(f, 0.0, 1.0));
      }
      return c;
    }

    // `top` laid over the opaque `under`.
    QColor over(const QColor& top, const QColor& under) {
      const double a = top.alphaF();
      return QColor::fromRgbF(top.redF() * a + under.redF() * (1 - a), top.greenF() * a + under.greenF() * (1 - a),
                              top.blueF() * a + under.blueF() * (1 - a));
    }

    // What a `background` value paints over `surface`: a gradient by the mean of its stops; nothing for `none` or a
    // palette() role.
    std::optional<QColor> backgroundOf(const QString& value, const QColor& surface) {
      if (value.contains(QLatin1String("gradient"))) {
        double r = 0, g = 0, b = 0;
        int n = 0;
        for (auto it = colorRe().globalMatch(value); it.hasNext(); ++n) {
          const QColor c = over(colorOf(it.next()), surface);
          r += c.redF(), g += c.greenF(), b += c.blueF();
        }
        if (n == 0) return std::nullopt;
        return QColor::fromRgbF(r / n, g / n, b / n);
      }
      const QRegularExpressionMatch m = colorRe().match(value);
      if (m.hasMatch()) return over(colorOf(m), surface);
      const QColor named(value.trimmed().section(QLatin1Char(' '), 0, 0));   // `white`, `black`
      return named.isValid() ? std::optional<QColor>(over(named, surface)) : std::nullopt;
    }

    // A selector without its states (`:hover`, `:!editable`), a sub-control's `::` kept.
    QString baseOf(const QString& selector) {
      static const QRegularExpression state(QStringLiteral(R"((?<!:):(?!:)!?[A-Za-z-]+)"));
      return QString(selector).remove(state).simplified();
    }

    // The sheet with every comment blanked to spaces, so braces, colons and colours inside one are never read.
    QString masked(const QString& sheet) {
      QString out = sheet;
      for (qsizetype at = out.indexOf(QLatin1String("/*")); at >= 0; at = out.indexOf(QLatin1String("/*"), at)) {
        qsizetype end = out.indexOf(QLatin1String("*/"), at + 2);
        end = end < 0 ? out.size() : end + 2;
        for (qsizetype i = at; i < end; ++i) out[i] = QLatin1Char(' ');
        at = end;
      }
      return out;
    }

    struct Decl {
      QString prop;
      qsizetype start = 0;   // the value's span in the sheet
      QString value;
    };
    struct Rule {
      QStringList selectors;
      std::vector<Decl> decls;
    };

    std::vector<Rule> rulesOf(const QString& text) {
      std::vector<Rule> rules;
      qsizetype from = 0;
      for (qsizetype open = text.indexOf(QLatin1Char('{')); open >= 0; open = text.indexOf(QLatin1Char('{'), from)) {
        qsizetype close = text.indexOf(QLatin1Char('}'), open);
        if (close < 0) close = text.size();
        Rule rule;
        for (const QString& s : text.mid(from, open - from).split(QLatin1Char(','), Qt::SkipEmptyParts))
          if (!s.trimmed().isEmpty()) rule.selectors << s.simplified();
        for (qsizetype at = open + 1; at < close;) {
          qsizetype semi = text.indexOf(QLatin1Char(';'), at);
          if (semi < 0 || semi > close) semi = close;
          const qsizetype colon = text.indexOf(QLatin1Char(':'), at);
          if (colon >= 0 && colon < semi)
            rule.decls.push_back({text.mid(at, colon - at).trimmed().toLower(), colon + 1, text.mid(colon + 1, semi - colon - 1)});
          at = semi + 1;
        }
        rules.push_back(std::move(rule));
        from = close + 1;
      }
      return rules;
    }

    std::optional<QColor> ownBackground(const Rule& rule, const QColor& surface) {
      std::optional<QColor> bg;
      for (const Decl& d : rule.decls)
        if (d.prop == QLatin1String("background") || d.prop == QLatin1String("background-color"))
          bg = backgroundOf(d.value, surface);
      return bg;
    }
  }  // namespace

  QString solidBorders(const QString& sheet, const QColor& surface) {
    const QColor ground = over(surface, QColor(Qt::black));   // opaque, whatever it came as
    const std::vector<Rule> rules = rulesOf(masked(sheet));
    // A stateless rule's background stands behind every state rule of the same selector.
    QHash<QString, QColor> grounds;
    for (const Rule& rule : rules)
      if (const auto bg = ownBackground(rule, ground))
        for (const QString& s : rule.selectors)
          if (baseOf(s) == s) grounds.insert(s, *bg);
    struct Edit {
      qsizetype at, length;
      QString text;
    };
    std::vector<Edit> edits;
    for (const Rule& rule : rules) {
      std::optional<QColor> backing = ownBackground(rule, ground);
      for (qsizetype i = 0; !backing && i < rule.selectors.size(); ++i)
        if (const auto it = grounds.constFind(baseOf(rule.selectors[i])); it != grounds.cend()) backing = *it;
      for (const Decl& d : rule.decls) {
        if (d.prop != QLatin1String("border") && d.prop != QLatin1String("border-color")) continue;
        if (d.value.contains(QLatin1String("gradient"))) continue;
        for (auto it = colorRe().globalMatch(d.value); it.hasNext();) {
          const QRegularExpressionMatch m = it.next();
          const QColor c = colorOf(m);
          if (c.alpha() == 255 || c.alpha() == 0) continue;   // already whole, or nothing painted
          edits.push_back({d.start + m.capturedStart(), m.capturedLength(), over(c, backing.value_or(ground)).name()});
        }
      }
    }
    QString out = sheet;
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.at > b.at; });
    for (const Edit& e : edits) out.replace(e.at, e.length, e.text);
    return out;
  }

  namespace {
    struct Ground { QColor color; };
    QColor& sheetGround() { return lookSlot<Ground>().color; }
    // A widget's sheet is re-set on every restyle: each distinct one is flattened once per ground.
    struct Flattened { QHash<QString, QString> made; };
    QHash<QString, QString>& memo() { return lookSlot<Flattened>().made; }
  }  // namespace

  void setSheetGround(const QColor& ground) {
    if (ground == sheetGround()) return;
    sheetGround() = ground;
    memo().clear();
  }

  QString solidSheet(const QString& sheet) {
    if (sheet.isEmpty() || !sheet.contains(QLatin1String("border"))) return sheet;
    if (!sheetGround().isValid()) setSheetGround(lookPalette().color(QPalette::Window));
    if (const auto it = memo().constFind(sheet); it != memo().cend()) return *it;
    if (memo().size() > 512) memo().clear();
    return memo().insert(sheet, solidBorders(sheet, sheetGround())).value();
  }

}  // namespace stencil::support
