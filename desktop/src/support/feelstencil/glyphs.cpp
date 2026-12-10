#include "glyphs.hpp"

#include "../icon/iconSet.hpp"

#include <QHash>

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
        const QString dots = QStringLiteral(R"(<path d="%1%2%3"/>)").arg(circlePath(5, 12, 2.2), circlePath(12, 12, 2.2), circlePath(19, 12, 2.2));
        QHash<QString, QString> t;
        t.insert("gear", QStringLiteral(R"(<path d="%1%2"/>)").arg(cogPath(12, 12, 10, 7.4, 8), circlePath(12, 12, 3.2)));
        t.insert("image", QStringLiteral(R"(<path d="%1%2"/><path d="%3"/>)").arg(circlePath(12, 12, 9.5), circlePath(12, 12, 3.6), circlePath(12, 12, 1.6)));
        t.insert("dots", dots);
        t.insert("more", dots);
        t.insert("play", R"(<path d="M7 4.6v14.8a1 1 0 0 0 1.5.86l11.9-7.4a1 1 0 0 0 0-1.72L8.5 3.74A1 1 0 0 0 7 4.6Z"/>)");
        t.insert("pause", R"(<rect x="6" y="4" width="4" height="16"/><rect x="14" y="4" width="4" height="16"/>)");
        t.insert("stop", R"(<rect x="5" y="5" width="14" height="14"/>)");
        t.insert("folder", R"(<path d="M2.5 5h6.7l2 2.2h10.3V9h-19Z"/><path d="M2.5 10.3h19V20h-19Z"/>)");
        t.insert("globe", QStringLiteral(R"(<path d="%1"/><g fill="none" stroke="%c" stroke-width="1.6" stroke-linecap="round">)"
                                         R"(<ellipse cx="12" cy="12" rx="4" ry="9"/><path d="M12 2.8v18.4M3 12h18"/></g>)").arg(circlePath(12, 12, 9.4)));
        t.insert("message", R"(<path d="M3 3.5h18v13H12l-5 4.3V16.5H3Z"/>)");
        t.insert("pin", R"(<path d="M15.6 2.4 21.6 8.4 19.9 9.4 16.6 12.7 17 17 15.4 18.6 11.6 14.8 5 21.4 3.4 21.4 3.4 19.4 9.6 12.6 5.6 8.6 7.2 7 11.4 7.4 14.6 4.1Z"/>)");
        t.insert("moon", R"(<path d="M20.2 14.6A8.6 8.6 0 1 1 9.4 3.8a7 7 0 0 0 10.8 10.8Z"/>)");
        t.insert("sun", QStringLiteral(R"(<path d="%1"/><g fill="none" stroke="currentColor" stroke-width="2.4">)"
                                       R"(<path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9 7 7M17 17l2.1 2.1M4.9 19.1 7 17M17 7l2.1-2.1"/></g>)").arg(circlePath(12, 12, 4.8)));
        t.insert("trash", R"(<path d="M9 3h6l.7 1.6H20v2.1H4V4.6h4.3Z"/><path d="M5.4 8.4h13.2L17.4 21H6.6ZM9.2 11v7.4h1.5V11Zm4.1 0v7.4h1.5V11Z"/>)");
        t.insert("lock", R"(<path d="M8 11V8a4 4 0 0 1 8 0v3" fill="none" stroke="currentColor" stroke-width="2.4"/>)"
                         R"(<path d="M4 10.5h16V21H4ZM12 13.4a1.4 1.4 0 0 0-.7 2.6V18h1.4v-2a1.4 1.4 0 0 0-.7-2.6Z"/>)");
        return t;
      }();
      return table;
    }
  }  // namespace

  QStringList feelStencilSolidNames() { return solids().keys(); }

  QString feelStencilIconArt(const QString& name, const QString& cut) {
    if (const QString solid = solids().value(name); !solid.isEmpty()) {
      QString art = solid;
      return QStringLiteral(R"(<g fill="currentColor" stroke="none" fill-rule="evenodd">%1</g>)").arg(art.replace(QLatin1String("%c"), cut));
    }
    const QString line = stencil::gui::lineArtMarkup(name);
    if (line.isEmpty()) return QString();
    return QStringLiteral(R"(<g fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="square" stroke-linejoin="miter">%1</g>)").arg(line);
  }

}  // namespace stencil::support
