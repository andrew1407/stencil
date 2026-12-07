#include "icons.hpp"

#include "inks.hpp"
#include "../icon/iconMotion.hpp"
#include "../icon/iconSet.hpp"
#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>

namespace stencil::support {

  namespace {
    const CreedStroke HOT_HALO{1.7, QColor(240, 214, 110, 191), 3};   // tiles.css :hover .ic: the gold glow round a lit glyph
    constexpr int IDLE_GLYPHS_KEPT = 8;   // rest and hot, at the card's sizes and the screens' ratios
  }  // namespace

  QPixmap creedIconPixmap(const QString& name, int size, qreal dpr, int gap, const QColor& ink, bool bare, const CreedStroke& line) {
    return creedMarkupPixmap(stencil::gui::lineArtMarkup(name), size, dpr, gap, ink, bare, line);
  }

  QPixmap creedMarkupPixmap(QString inner, int size, qreal dpr, int gap, const QColor& ink, bool bare, const CreedStroke& line) {
    if (inner.isEmpty() || size <= 0) return QPixmap();
    inner.replace(QLatin1String("currentColor"), ink.name());
    const QString doc = QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="%1" )"
                                       R"(stroke-width="%3" stroke-linecap="round" stroke-linejoin="round">%2</svg>)")
                            .arg(ink.name(), inner).arg(line.stroke);
    QImage glyph(QSize(size, size) * dpr, QImage::Format_ARGB32_Premultiplied);
    glyph.fill(Qt::transparent);
    {
      QPainter p(&glyph);
      p.setRenderHint(QPainter::Antialiasing, true);
      QSvgRenderer(doc.toUtf8()).render(&p, QRectF(glyph.rect()));
    }
    QImage out(QSize(size + std::max(0, gap), size) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    if (!bare) {   // drop-shadow(0 0 Npx colour): its own shape, blurred round it (a CSS blur of N is a sigma of N / 2)
      QImage halo(out.size(), QImage::Format_ARGB32_Premultiplied);
      halo.fill(Qt::transparent);
      {
        QPainter q(&halo);
        q.drawImage(QPointF(0, 0), silhouetteOf(glyph, line.halo));
      }
      rwBlur(halo, line.haloPx / 2 * dpr, false);
      p.drawImage(QPointF(0, 0), halo);
    }
    p.setOpacity(ink.alphaF());   // an SVG colour carries no alpha: --cr-dim's .42 is laid on here
    p.drawImage(QPointF(0, 0), glyph);
    p.end();
    QPixmap pm = QPixmap::fromImage(out);
    pm.setDevicePixelRatio(dpr);
    return pm;
  }

  bool addCreedIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) {
    if (!icon || !stencil::gui::hasIcon(name)) return false;
    addCreedMarkupStates(icon, stencil::gui::lineArtMarkup(name), size, dpr, gap);
    return true;
  }

  void addCreedMarkupStates(QIcon* icon, const QString& inner, int size, qreal dpr, int gap) {
    const CreedTokens& t = creedTokensNow();
    const QPixmap rest = creedMarkupPixmap(inner, size, dpr, gap, Qt::white);
    const QPixmap hot = creedMarkupPixmap(inner, size, dpr, gap, t.gold, false, HOT_HALO);
    const QPixmap chosen = creedMarkupPixmap(inner, size, dpr, gap, t.goldInk);
    const QPixmap dead = creedMarkupPixmap(inner, size, dpr, gap, t.dim, true);
    icon->addPixmap(rest, QIcon::Normal, QIcon::Off);
    icon->addPixmap(hot, QIcon::Active, QIcon::Off);
    icon->addPixmap(chosen, QIcon::Selected, QIcon::Off);   // windows.css: a hovered menu row's glyph in its pale gold
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected}) icon->addPixmap(chosen, mode, QIcon::On);
    icon->addPixmap(dead, QIcon::Disabled, QIcon::Off);
    icon->addPixmap(dead, QIcon::Disabled, QIcon::On);
  }

  QIcon creedRingIcon(const QString& name, bool danger, int size, qreal dpr) {
    if (!stencil::gui::hasIcon(name)) return QIcon();
    return creedRingMarkupIcon(stencil::gui::lineArtMarkup(name), danger, size, dpr);
  }

  QIcon creedRingMarkupIcon(const QString& inner, bool danger, int size, qreal dpr) {
    const CreedTokens& t = creedTokensNow();
    const CreedStroke bold{2.3, QColor(0, 0, 0, 217), 1.5};
    QIcon icon;
    icon.addPixmap(creedMarkupPixmap(inner, size, dpr, 0, danger ? QColor("#f2b0a2") : QColor("#f3ebc6"), false, bold), QIcon::Normal, QIcon::Off);
    // tiles.css lens :hover: the glyph gold in its gold halo, as every other hovered glyph (user report).
    icon.addPixmap(creedMarkupPixmap(inner, size, dpr, 0, t.gold, false, {2.3, QColor(246, 232, 160, 204), 3}), QIcon::Active, QIcon::Off);
    const QPixmap chosen = creedMarkupPixmap(inner, size, dpr, 0, t.goldInk, false, bold);
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active}) icon.addPixmap(chosen, mode, QIcon::On);
    const QPixmap dead = creedMarkupPixmap(inner, size, dpr, 0, t.dim, true, {2, QColor(), 0});
    icon.addPixmap(dead, QIcon::Disabled, QIcon::Off);
    icon.addPixmap(dead, QIcon::Disabled, QIcon::On);
    return icon;
  }

  QImage creedIdleGlyph(bool hot, int size, qreal dpr, double glyphMs) {
    const QString name = QStringLiteral("image");
    const QColor gold = creedTokensNow().gold;
    if (const stencil::gui::IconMotionSpec* spec = glyphMs >= 0 ? stencil::gui::iconMotionFor(name) : nullptr) {
      const QString posed = stencil::gui::iconMotionMarkup(name, *spec, glyphMs);
      return (hot ? creedMarkupPixmap(posed, size, dpr, 0, gold, false, HOT_HALO)
                  : creedMarkupPixmap(posed, size, dpr, 0, Qt::white, true)).toImage();
    }
    // The card repaints under the moving sky every frame: the SVG and its halo blur are drawn once per key.
    static stencil::gui::LruCache<std::pair<QString, QRgb>, QImage> kept(IDLE_GLYPHS_KEPT);
    const std::pair<QString, QRgb> key{QStringLiteral("%1/%2@%3").arg(hot).arg(size).arg(dpr), hot ? gold.rgba() : 0u};
    if (const QImage* hit = kept.find(key)) return *hit;
    return kept.insert(key, (hot ? creedIconPixmap(name, size, dpr, 0, gold, false, HOT_HALO)
                                 : creedIconPixmap(name, size, dpr, 0, Qt::white, true)).toImage());
  }

}  // namespace stencil::support
