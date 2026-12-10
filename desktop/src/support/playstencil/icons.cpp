#include "icons.hpp"

#include "inks.hpp"
#include "../icon/iconSet.hpp"
#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QHash>
#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>

namespace stencil::support {

  namespace {
    constexpr int IDLE_GLYPHS_KEPT = 8;   // rest and hot, at the card's sizes and the screens' ratios
    const QColor DROP(0, 0, 0, 89);       // tiles.css .ic: drop-shadow(0 1px 1.5px rgba(0, 0, 0, .35))

    PsGlyphFx rest() { return {DROP, 1, 1.5, 1}; }
    PsGlyphFx halo(qreal blur, qreal scale = 1) { return {playStencilTokensNow().halo, 0, blur, scale}; }

    // `doc`, drawn in the face's ink, re-inked in `to`: its face, its foot and its faint fills.
    QString reinked(QString doc, const QColor& to) {
      const PsGlyphInk from = psInksNow(playStencilTokensNow().ink), want = psInksNow(to);
      return doc.replace(psOklabMix(from.ink, 0.72, from.foot).name(), psOklabMix(want.ink, 0.72, want.foot).name())
          .replace(from.ink.name(), want.ink.name());
    }

    QIcon statesOf(const QString& doc, int size, qreal dpr, int gap) {
      const PsTokens& t = playStencilTokensNow();
      QIcon icon;
      const QPixmap lit = psDocPixmap(doc, size, dpr, gap, rest());
      icon.addPixmap(lit, QIcon::Normal, QIcon::Off);
      icon.addPixmap(psDocPixmap(doc, size, dpr, gap, halo(4)), QIcon::Active, QIcon::Off);
      icon.addPixmap(lit, QIcon::Selected, QIcon::Off);
      for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected}) icon.addPixmap(lit, mode, QIcon::On);
      QColor dim = t.dim;
      const QPixmap dead = psDocPixmap(reinked(doc, dim), size, dpr, gap, {});
      QPixmap faded(dead.size());
      faded.fill(Qt::transparent);
      {
        QPainter p(&faded);
        p.setOpacity(dim.alphaF());   // an SVG colour carries no alpha: --ps-dim's is laid on here
        p.drawPixmap(0, 0, dead);
      }
      faded.setDevicePixelRatio(dpr);
      icon.addPixmap(faded, QIcon::Disabled, QIcon::Off);
      icon.addPixmap(faded, QIcon::Disabled, QIcon::On);
      return icon;
    }

    // A swelled glyph's whole picture by the cache key of the one its icon holds, which its box would cut; kept as long as
    // the toolbar's icon cache keeps the icon (look.cpp toolIcon).
    QHash<qint64, QPixmap>& roomy() { static QHash<qint64, QPixmap> kept; return kept; }
    QPixmap posed(const QString& doc, int size, qreal dpr, const PsGlyphFx& fx) {
      const QPixmap boxed = psDocPixmap(doc, size, dpr, 0, fx);
      roomy().insert(boxed.cacheKey(), psDocPixmap(doc, size, dpr, 0, fx, PS_TOOL_ROOM_PX));
      return boxed;
    }

    QIcon toolStates(const QString& doc, int size, qreal dpr) {
      QIcon icon;
      icon.addPixmap(psDocPixmap(doc, size, dpr, 0, rest()), QIcon::Normal, QIcon::Off);
      icon.addPixmap(posed(doc, size, dpr, halo(5, 1.25)), QIcon::Active, QIcon::Off);   // :hover scale(1.25)
      const QPixmap chosen = posed(doc, size, dpr, halo(6, 1.15));                       // .active scale(1.15)
      for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active}) icon.addPixmap(chosen, mode, QIcon::On);
      const QIcon all = statesOf(doc, size, dpr, 0);
      for (const QIcon::State s : {QIcon::Off, QIcon::On}) icon.addPixmap(all.pixmap(QSize(size, size), dpr, QIcon::Disabled, s), QIcon::Disabled, s);
      return icon;
    }
  }  // namespace

  PsGlyphInk psInksNow(const QColor& ink) {
    const PsTokens& t = playStencilTokensNow();
    return {QColor(ink.rgb()), t.glyphFoot, t.cut};
  }

  QPixmap psDocPixmap(const QString& doc, int size, qreal dpr, int gap, const PsGlyphFx& fx, int pad) {
    if (doc.isEmpty() || size <= 0) return QPixmap();
    QImage glyph(QSize(size + 2 * pad, size + 2 * pad) * dpr, QImage::Format_ARGB32_Premultiplied);
    glyph.fill(Qt::transparent);
    {
      QPainter p(&glyph);
      p.setRenderHint(QPainter::Antialiasing, true);
      const QRectF box(QPointF(pad, pad) * dpr, QSizeF(size, size) * dpr);
      const qreal grow = (fx.scale - 1) / 2;
      QSvgRenderer(doc.toUtf8()).render(&p, box.adjusted(-box.width() * grow, -box.height() * grow, box.width() * grow, box.height() * grow));
    }
    QImage out(QSize(size + std::max(0, gap) + 2 * pad, size + 2 * pad) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    if (fx.color.isValid() && fx.blurPx > 0) {   // a filter drop-shadow's blur N is its sigma, swelled with the glyph (filter before transform)
      QImage shade(out.size(), QImage::Format_ARGB32_Premultiplied);
      shade.fill(Qt::transparent);
      {
        QPainter q(&shade);
        q.drawImage(QPointF(0, fx.dy * dpr), silhouetteOf(glyph, fx.color));
      }
      rwBlur(shade, fx.blurPx * fx.scale * dpr, false);
      p.drawImage(QPointF(0, 0), shade);
    }
    p.drawImage(QPointF(0, 0), glyph);
    p.end();
    QPixmap pm = QPixmap::fromImage(out);
    pm.setDevicePixelRatio(dpr);
    return pm;
  }

  bool addPlayStencilIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) {
    const QString doc = playStencilIconSvg(name, psInksNow(playStencilTokensNow().ink));
    if (!icon || doc.isEmpty()) return false;
    *icon = statesOf(doc, size, dpr, gap);
    return true;
  }

  QIcon playStencilPosedIcon(const QString& doc, int size, qreal dpr, int gap, int tool) {
    if (!doc.startsWith(QLatin1String("<svg"))) return QIcon();
    if (tool < 0) return statesOf(doc, size, dpr, gap);
    return toolStates(tool == 1 ? reinked(doc, playStencilTokensNow().dangerGlyph) : doc, size, dpr);
  }

  QIcon playStencilToolIcon(const QString& name, bool danger, int size, qreal dpr) {
    const PsTokens& t = playStencilTokensNow();
    const QString doc = playStencilIconSvg(name, psInksNow(danger ? t.dangerGlyph : t.ink));
    return doc.isEmpty() ? QIcon() : toolStates(doc, size, dpr);
  }

  QPixmap playStencilToolRoom(const QPixmap& drawn) { return roomy().value(drawn.cacheKey()); }

  QImage playStencilIdleGlyph(bool hot, int size, qreal dpr) {
    static stencil::gui::LruCache<std::pair<QString, QRgb>, QImage> kept(IDLE_GLYPHS_KEPT);
    const PsTokens& t = playStencilTokensNow();
    const std::pair<QString, QRgb> key{QStringLiteral("%1/%2@%3").arg(hot).arg(size).arg(dpr), t.ink.rgba() ^ t.glyphFoot.rgba()};
    if (const QImage* hit = kept.find(key)) return *hit;
    const QString doc = playStencilIconSvg(QStringLiteral("image"), psInksNow(t.ink));
    return kept.insert(key, psDocPixmap(doc, size, dpr, 0, hot ? halo(4) : rest()).toImage());
  }

}  // namespace stencil::support
