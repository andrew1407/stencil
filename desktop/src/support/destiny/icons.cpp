#include "icons.hpp"

#include "config.hpp"
#include "runes/tables.hpp"
#include "../LruCache.hpp"
#include "../icon/iconMotion.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>

namespace stencil::support {

  namespace {
    constexpr int RASTERS_KEPT = 128;

    const runes::RuneTable& table() {
      static const runes::RuneTable t = [] {
        runes::RuneTable all = runes::editingRunes();
        all.insert(runes::documentRunes());
        all.insert(runes::chromeRunes());
        return all;
      }();
      return t;
    }

    QString sheen(const QString& id, const DestinySheen& stops) {
      const DsRuneLook& look = destinyConfig().icons;
      QString out = QStringLiteral(R"(<defs><linearGradient id="%1" gradientUnits="userSpaceOnUse" x1="0" y1="2" x2="0" y2="22">)").arg(id);
      const QString over[3] = {stops.g1, stops.g2, stops.g3};
      for (int i = 0; i < look.sheen.size(); ++i) {
        const QString hex = i < 3 && !over[i].isEmpty() ? over[i] : look.sheen[i].first;
        out += QStringLiteral(R"(<stop offset="%1" stop-color="%2"/>)").arg(runes::num(look.sheen[i].second), hex);
      }
      return out + QStringLiteral("</linearGradient></defs>");
    }

    // The 16-unit emblem `doc` at `scale` device pixels a unit.
    QImage rasterOf(const QString& doc, int scale) {
      QImage img(QSize(16, 16) * scale, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing, true);
      QSvgRenderer(doc.toUtf8()).render(&p);
      p.end();
      return img;
    }

    QString paintPart(const runes::Part& part, const QString& fill) {
      const DsRuneLook& look = destinyConfig().icons;
      const QString solid = part.s.isEmpty() ? QString() : runes::pathOf(part.s);
      QString out = part.cls.isEmpty() ? QStringLiteral("<g>") : QStringLiteral(R"(<g class="%1">)").arg(part.cls);
      if (!solid.isEmpty())
        out += QStringLiteral(R"(<path d="%1" fill="%2" stroke="%2" stroke-width="%3" stroke-linejoin="miter" stroke-miterlimit="3" )"
                              R"(stroke-dasharray="none"/><path d="%1" fill="%4" stroke="none"/>)")
                   .arg(solid, look.ink, runes::num(look.rim), fill);
      if (!part.i.isEmpty()) out += QStringLiteral(R"(<path d="%1" fill="%2" stroke="none"/>)").arg(runes::pathOf(part.i), look.ink);
      if (!part.k.isEmpty())
        out += QStringLiteral(R"(<path d="%1" fill="none" stroke="%2" stroke-width="%3" stroke-linecap="round" stroke-dasharray="none"/>)")
                   .arg(runes::linesOf(part.k), look.ink, runes::num(part.kw > 0 ? part.kw : look.cut));
      return out + QStringLiteral("</g>");
    }
  }  // namespace

  bool hasDestinyIcon(const QString& name) { return table().contains(name); }

  QStringList destinyIconNames() { return table().keys(); }

  QString destinyIconArt(const QString& name, const QString& id, const DestinySheen& stops) {
    const auto it = table().constFind(name);
    if (it == table().cend()) return QString();
    // Each hook's parts in a group of their own, in the order the hooks first appear, as the line-art's.
    QStringList order;
    QHash<QString, QString> groups;
    const QString fill = QStringLiteral("url(#%1)").arg(id);
    for (const runes::Part& p : *it) {
      if (!groups.contains(p.cls)) order << p.cls;
      groups[p.cls] += paintPart(p, fill);
    }
    QString out = sheen(id, stops) + QStringLiteral(R"(<g class="ds-rune">)");
    for (const QString& cls : order) out += QStringLiteral("<g>") + groups.value(cls) + QStringLiteral("</g>");
    return out + QStringLiteral("</g>");
  }

  // Each document is rendered on its own, so one fixed gradient id never collides.
  QString destinyIconSvg(const QString& name, const DestinySheen& stops) {
    const QString inner = destinyIconArt(name, QStringLiteral("ds"), stops);
    if (inner.isEmpty()) return QString();
    return QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24">%1</svg>)").arg(inner);
  }

  QString destinyPewterSvg(const QString& doc) {
    const DsRuneLook& look = destinyConfig().icons;
    const QString pewter[3] = {DESTINY_PEWTER.g1, DESTINY_PEWTER.g2, DESTINY_PEWTER.g3};
    QString out = doc;
    for (int i = 0; i < std::min<int>(3, look.sheen.size()); ++i)
      out.replace(QStringLiteral(R"(stop-color="%1")").arg(look.sheen[i].first), QStringLiteral(R"(stop-color="%1")").arg(pewter[i]));
    return out;
  }

  QImage destinyIconImage(const QString& name, int scale) {
    static stencil::gui::LruCache<std::pair<QString, int>, QImage> rasters(RASTERS_KEPT);
    const std::pair<QString, int> key{name, scale};
    if (const QImage* hit = rasters.find(key)) return *hit;
    const QString doc = destinyIconSvg(name);
    if (doc.isEmpty() || scale <= 0) return QImage();
    return rasters.insert(key, rasterOf(doc, scale));
  }

  QImage destinyPosedImage(const QString& name, double ms, int scale) {
    const stencil::gui::IconMotionSpec* spec = stencil::gui::iconMotionFor(name);
    const QString doc = spec ? stencil::gui::iconMotionMarkup(name, *spec, ms) : QString();
    if (!doc.startsWith(QLatin1String("<svg")) || scale <= 0) return destinyIconImage(name, scale);
    return rasterOf(doc, scale);
  }

  QPixmap destinyIconPixmap(const QString& name, int size, qreal dpr, int gap, const DestinySheen& stops) {
    const QString doc = destinyIconSvg(name, stops);
    if (doc.isEmpty() || size <= 0) return QPixmap();
    QImage glyph(QSize(size, size) * dpr, QImage::Format_ARGB32_Premultiplied);
    glyph.fill(Qt::transparent);
    {
      QPainter p(&glyph);
      p.setRenderHint(QPainter::Antialiasing, true);
      QSvgRenderer(doc.toUtf8()).render(&p, QRectF(glyph.rect()));
    }
    QImage out(QSize(size + std::max(0, gap), size) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QImage drop(out.size(), QImage::Format_ARGB32_Premultiplied);   // its own shape, 1px down, blurred 1px, 70% black
    drop.fill(Qt::transparent);
    {
      QPainter q(&drop);
      q.drawImage(QPointF(0, dpr), silhouetteOf(glyph, QColor(0, 0, 0, 179)));
    }
    rwBlur(drop, 0.5 * dpr, false);
    QPainter p(&out);
    p.drawImage(QPointF(0, 0), drop);
    p.drawImage(QPointF(0, 0), glyph);
    p.end();
    QPixmap pm = QPixmap::fromImage(out);
    pm.setDevicePixelRatio(dpr);
    return pm;
  }

  bool addDestinyIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) {
    if (!icon || !hasDestinyIcon(name)) return false;
    const QPixmap rest = destinyIconPixmap(name, size, dpr, gap, {});
    const QPixmap dead = destinyIconPixmap(name, size, dpr, gap, DESTINY_PEWTER);
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected}) {
      icon->addPixmap(rest, mode, QIcon::Off);
      icon->addPixmap(rest, mode, QIcon::On);
    }
    icon->addPixmap(dead, QIcon::Disabled, QIcon::Off);
    icon->addPixmap(dead, QIcon::Disabled, QIcon::On);
    return true;
  }

}  // namespace stencil::support
