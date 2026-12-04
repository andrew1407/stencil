#include "tipLook.hpp"
#include "skinPrefs.hpp"
#include "../../support/theme/themeTokens.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/retrowave/faces.hpp"
#include "../../support/retrowave/tokens.hpp"
#include "../../support/retrowave/glow.hpp"
#include "../../support/retrowave/ground.hpp"
#include "../../support/webcore/stylesheet.hpp"
#include "../../support/vice/inks.hpp"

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

    QColor mixBlack(const QColor& c, double share) {   // color-mix(in srgb, c share, #000)
      return QColor::fromRgbF(float(c.redF() * share), float(c.greenF() * share), float(c.blueF() * share), c.alphaF());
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

    // webcore/tokens.css points the tooltip set at its yellow note; notices.css gives the box a 1px black rim.
    void webcore(TipLook& l, bool dark) {
      const auto wc = [dark](const char* n) { return support::webcoreToken(n, dark); };
      l.box = l.td = wc("--wc-tip-bg");
      l.th = wc("--wc-face");
      l.edge = l.grid = wc("--wc-dark");
      l.thInk = l.tdInk = wc("--wc-tip-ink");
      l.muted = wc("--wc-muted");
      l.edgePx = 1;
      l.radius = 0;   // webcore/chrome.css: no corner anywhere
      l.pad = QMargins(6, 3, 6, 3);
      l.shadowBlur = 0;
    }
  }  // namespace

  TipLook tipLookNow(bool dark) {
    TipLook l;
    baseTokens(l, dark);
    l.font = QApplication::font();
    if (support::isWebcore()) webcore(l, dark);
    if (support::isAqua()) {   // aqua/notices.css: square, a darkened 1px rim, a short drop, 4px 8px of air
      l.edge = mixBlack(l.edge, 0.8);
      l.edgePx = 1;
      l.radius = 0;
      l.pad = QMargins(8, 4, 8, 4);
      l.shadow = QColor(0, 0, 0, 77);
      l.shadowY = 2;
      l.shadowBlur = 6;
    }
    if (support::isRetrowave()) {   // retrowave/windows.css: the panel in a lit neon tube (paintTipLight)
      const support::RetrowaveTokens& t = support::retrowaveTokensNow(dark);
      const support::RwFace f = support::rwFace(support::RwKind::WINDOW, support::RwState(), t);
      l.box = t.panel;
      l.edgePx = 1.5;
      l.radius = f.radius;
      l.shadowBlur = 0;
      for (const support::RwShadow& s : f.outer) l.glowRoom = std::max(l.glowRoom, int(std::ceil(s.blur)));
    }
    if (support::isVice()) {   // vice/windows.css: the game's help box, a sheer black band, no rim, corner or drop
      l.box = support::VC_TIP_BAND;
      l.edgePx = 0;
      l.radius = 0;
      l.shadowBlur = 0;
      l.font.setFamilies({QStringLiteral("Arial Rounded MT Bold"), QStringLiteral("Trebuchet MS"), QStringLiteral("Verdana")});
      l.font.setWeight(QFont::DemiBold);
      l.font.setLetterSpacing(QFont::PercentageSpacing, 102);
    }
    l.font.setPixelSize(TABLE_PX);
    return l;
  }

  void paintTipLight(QPainter& p, const QRect& box, bool over) {
    if (!support::isRetrowave()) return;
    const support::RwFace f = support::rwFace(support::RwKind::WINDOW, support::RwState(), support::retrowaveTokensNow());
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    if (over) support::rwStrokeTube(p, box, f);
    else support::paintShadows(p, box, f.radius, f.outer);
    p.restore();
  }

}  // namespace stencil::gui
