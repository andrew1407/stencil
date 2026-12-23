#include "tipLook.hpp"
#include "../../support/look/lookDress.hpp"
#include "../../support/theme/themeTokens.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>

#include <algorithm>
#include <array>
#include <cmath>

namespace stencil::gui {

  namespace {
    constexpr int TABLE_PX = 15;   // .tooltip-table font-size

    // The skin's own value for a base token, else the plain theme's (tokens.css re-points only some).
    QColor token(const char* css, bool dark) {
      const QColor c = support::skinLook().token(css, dark);
      return c.isValid() ? c : themeToken(css, dark);
    }

    // themeTokens.json --shadow, light then dark: written rgba(r,g,b,a), which QColor cannot read. Parsed once.
    const std::array<QColor, 2>& shadowFaces() {
      static const std::array<QColor, 2> faces = [] {
        std::array<QColor, 2> out{QColor(0, 0, 0, 0), QColor(0, 0, 0, 0)};
        QFile f(QStringLiteral(":/config/themeTokens.json"));
        if (!f.open(QIODevice::ReadOnly)) return out;
        const QJsonObject shadow = QJsonDocument::fromJson(f.readAll()).object().value("tokens").toObject().value("--shadow").toObject();
        for (int face = 0; face < 2; ++face) {
          const QString v = shadow.value(face ? "dark" : "light").toString();
          if (!v.endsWith(QLatin1Char(')'))) continue;
          const QStringList n = v.mid(v.indexOf('(') + 1).chopped(1).split(',');
          if (n.size() == 4) out[face] = QColor::fromRgbF(n[0].toFloat() / 255, n[1].toFloat() / 255, n[2].toFloat() / 255, n[3].toFloat());
        }
        return out;
      }();
      return faces;
    }

    void baseTokens(TipLook& l, bool dark) {
      l.box = token("--bg-tooltip", dark);
      l.edge = l.grid = token("--border-tooltip", dark);
      l.th = token("--bg-tt-th", dark);
      l.td = token("--bg-tt-td", dark);
      l.thInk = token("--text-tt-header", dark);
      l.tdInk = token("--text-tooltip", dark);
      l.muted = token("--text-muted", dark);
      l.shadow = token("--shadow", dark);
      if (!l.shadow.isValid()) l.shadow = shadowFaces()[dark ? 1 : 0];
    }
  }  // namespace

  TipLook tipLookNow(bool dark) {
    TipLook l;
    baseTokens(l, dark);
    l.font = support::lookFont();
    support::skinLook().restyleTip(l, dark);
    l.font.setPixelSize(TABLE_PX);
    return l;
  }

  void paintTipLight(QPainter& p, const QRect& box, bool over) { support::skinLook().paintTipLight(p, box, over); }

}  // namespace stencil::gui
