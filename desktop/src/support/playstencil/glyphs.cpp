#include "glyphs.hpp"

#include "../icon/iconSet.hpp"
#include "../retrowave/tokens.hpp"

#include <QHash>
#include <QRegularExpression>

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double PI = 3.14159265358979323846;
    QString n2(double v) { return QString::number(std::round(v * 100) / 100); }
    QString circlePath(double cx, double cy, double r) {
      return QStringLiteral("M%1 %2a%3 %3 0 1 0 %4 0a%3 %3 0 1 0 %5 0Z").arg(n2(cx - r), n2(cy), n2(r), n2(2 * r), n2(-2 * r));
    }
    // A cog of `teeth` square-cut teeth: each tooth spans 40% of its pitch at the tip and 60% at the root.
    QString cogPath(double cx, double cy, double rTip, double rRoot, int teeth) {
      const auto at = [&](double r, double a) { return n2(cx + r * std::cos(a)) + ' ' + n2(cy + r * std::sin(a)); };
      const double pitch = 2 * PI / teeth;
      QStringList pts;
      for (int k = 0; k < teeth; ++k) {
        const double a = k * pitch - PI / 2;
        pts << at(rRoot, a - 0.3 * pitch) << at(rTip, a - 0.2 * pitch) << at(rTip, a + 0.2 * pitch) << at(rRoot, a + 0.3 * pitch);
      }
      return 'M' + pts.join('L') + 'Z';
    }

    const QHash<QString, QString>& solids() {
      static const QHash<QString, QString> table = [] {
        const QString cut = QStringLiteral(R"(stroke="%c" stroke-width="1.3" fill="none" stroke-linecap="round")");
        const QString dots = QStringLiteral(R"(<path d="%1%2%3"/>)").arg(circlePath(5, 12, 2.3), circlePath(12, 12, 2.3), circlePath(19, 12, 2.3));
        QHash<QString, QString> t;
        t.insert("gear", QStringLiteral(R"(<path d="%1%2"/>)").arg(cogPath(12, 12, 10, 7.4, 8), circlePath(12, 12, 3.2)));
        t.insert("image", QStringLiteral(R"(<path d="M3 8.5a2 2 0 0 1 2-2h2.6l1.5-2.2h5.8l1.5 2.2H19a2 2 0 0 1 2 2V18a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2Z%1M17.2 8.6h1.8V10h-1.8Z"/><path d="%2"/>)")
                              .arg(circlePath(12, 13, 4.2), circlePath(12, 13, 2.5)));
        t.insert("dots", dots);
        t.insert("more", dots);
        t.insert("play", R"(<path d="M7 4.6v14.8a1 1 0 0 0 1.5.86l11.9-7.4a1 1 0 0 0 0-1.72L8.5 3.74A1 1 0 0 0 7 4.6Z"/>)");
        t.insert("pause", R"(<rect x="6" y="4" width="4" height="16" rx="1"/><rect x="14" y="4" width="4" height="16" rx="1"/>)");
        t.insert("stop", R"(<rect x="5" y="5" width="14" height="14" rx="2.2"/>)");
        t.insert("folder", R"(<path d="M2.5 6.5A1.5 1.5 0 0 1 4 5h5.2l2 2.2H20a1.5 1.5 0 0 1 1.5 1.5V9h-19Z"/>)"
                           R"(<path d="M2.5 10.3h19v8.2A1.5 1.5 0 0 1 20 20H4a1.5 1.5 0 0 1-1.5-1.5Z"/>)");
        t.insert("globe", QStringLiteral(R"(<path d="%1"/><g %2><ellipse cx="12" cy="12" rx="4" ry="9"/>)"
                                         R"(<path d="M12 2.8v18.4M3 12h18M4.6 7.4h14.8M4.6 16.6h14.8"/></g>)").arg(circlePath(12, 12, 9.2), cut));
        t.insert("message", R"(<path d="M4 3.5h16a2 2 0 0 1 2 2v9.5a2 2 0 0 1-2 2h-8.2L7 20.8V17H4a2 2 0 0 1-2-2V5.5a2 2 0 0 1 2-2Z"/>)");
        t.insert("moon", R"(<path d="M20.2 14.6A8.6 8.6 0 1 1 9.4 3.8a7 7 0 0 0 10.8 10.8Z"/>)");
        t.insert("sun", QStringLiteral(R"~(<path d="%1"/><g stroke="url(#%g)" stroke-width="2.2" stroke-linecap="round">)~"
                                       R"(<path d="M12 2.5v2.4M12 19.1v2.4M2.5 12h2.4M19.1 12h2.4M5.3 5.3l1.7 1.7M17 17l1.7 1.7M5.3 18.7 7 17M17 7l1.7-1.7"/></g>)")
                            .arg(circlePath(12, 12, 4.6)));
        t.insert("trash", R"(<path d="M9 3h6l.7 1.6H20v2.1H4V4.6h4.3Z"/>)"
                          R"(<path d="M5.4 8.4h13.2l-1.1 11.3A1.5 1.5 0 0 1 16 21H8a1.5 1.5 0 0 1-1.5-1.3ZM9.2 11v7.4h1.5V11Zm4.1 0v7.4h1.5V11Z"/>)");
        t.insert("lock", R"~(<path d="M8 11V8a4 4 0 0 1 8 0v3" fill="none" stroke="url(#%g)" stroke-width="2.3"/>)~"
                         R"(<path d="M5 10.5h14a1 1 0 0 1 1 1V20a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1v-8.5a1 1 0 0 1 1-1ZM12 13.4a1.4 1.4 0 0 0-.7 2.6V18h1.4v-2a1.4 1.4 0 0 0-.7-2.6Z"/>)");
        return t;
      }();
      return table;
    }

    // tiles.css .ps-line: a closed shape without a fill of its own takes a faint one in the glyph's ink.
    QString faintFills(QString art, const QString& ink) {
      static const QRegularExpression CLOSED(QStringLiteral(R"(<(rect|circle|ellipse|polygon|path)\b([^>]*?)(/?)>)"));
      static const QRegularExpression ENDS_Z(QStringLiteral(R"(\bd="[^"]*[zZ]")"));
      QString out;
      qsizetype from = 0;
      for (auto it = CLOSED.globalMatch(art); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += art.mid(from, m.capturedStart() - from);
        QString tag = m.captured(0);
        const QString attrs = m.captured(2);
        const bool closed = m.captured(1) != QLatin1String("path") || ENDS_Z.match(attrs).hasMatch();
        if (closed && !attrs.contains(QLatin1String(" fill=")))
          tag.insert(1 + m.captured(1).size(), QStringLiteral(R"( fill="%1" fill-opacity="0.22")").arg(ink));
        out += tag;
        from = m.capturedEnd();
      }
      return out + art.mid(from);
    }
  }  // namespace

  QStringList playStencilSolidNames() { return solids().keys(); }
  QString playStencilSolid(const QString& name) { return solids().value(name); }

  QColor psOklabMix(const QColor& a, double k, const QColor& b) {
    const Oklch x = toOklch(a), y = toOklch(b);
    const double r = PI / 180;
    const double la = x.l * k + y.l * (1 - k);
    const double aa = x.c * std::cos(x.h * r) * k + y.c * std::cos(y.h * r) * (1 - k);
    const double bb = x.c * std::sin(x.h * r) * k + y.c * std::sin(y.h * r) * (1 - k);
    double h = std::atan2(bb, aa) / r;
    if (h < 0) h += 360;
    return fromOklchClipped({la, std::hypot(aa, bb), h});
  }

  QString playStencilIconSvg(const QString& name, const PsGlyphInk& inks) {
    const QString solid = playStencilSolid(name);
    if (solid.isEmpty() && !stencil::gui::hasIcon(name)) return QString();
    const QString ink = inks.ink.name(), id = QStringLiteral("psg");
    // White at the head, a touch sunk at the foot (icons.js light), so a dim or disabled glyph dims whole.
    const QString defs = QStringLiteral(R"(<defs><linearGradient id="%1" gradientUnits="userSpaceOnUse" x1="0" y1="2" x2="0" y2="22">)"
                                        R"(<stop offset="0" stop-color="%2"/><stop offset="1" stop-color="%3"/></linearGradient></defs>)")
                             .arg(id, ink, psOklabMix(inks.ink, 0.72, inks.foot).name());
    QString body;
    if (!solid.isEmpty()) {
      QString art = solid;
      art.replace(QLatin1String("%g"), id).replace(QLatin1String("%c"), inks.cut.name());
      body = QStringLiteral(R"~(<g fill="url(#%1)" fill-rule="evenodd">%2</g>)~").arg(id, art);
    } else {
      QString art = faintFills(stencil::gui::lineArtMarkup(name), ink);
      art.replace(QLatin1String("currentColor"), ink);
      body = QStringLiteral(R"~(<g fill="none" stroke="url(#%1)" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round">%2</g>)~")
                 .arg(id, art);
    }
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24">%1%2</svg>)").arg(defs, body);
  }

}  // namespace stencil::support
