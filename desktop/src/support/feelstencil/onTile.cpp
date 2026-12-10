#include "onTile.hpp"

#include "inks.hpp"
#include "lift.hpp"
#include "../LruCache.hpp"
#include "../skin/widgetKind.hpp"

#include <QLabel>
#include <QAbstractButton>
#include <QIconEngine>
#include <QPaintDevice>
#include <QPainter>
#include <QToolBar>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int NEAR_INK = 60;   // RGB distance within which an antialiased pixel still reads as the same ink

    int distance(QRgb a, const QColor& b) {
      return std::abs(qRed(a) - b.red()) + std::abs(qGreen(a) - b.green()) + std::abs(qBlue(a) - b.blue());
    }
    // The most opaque pixel off the cut: the ink the pictogram was drawn in.
    QColor inkOf(const QImage& img, const QColor& cut) {
      int best = -1;
      QColor ink;
      for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
          const QRgb px = qUnpremultiply(img.pixel(x, y));
          if (qAlpha(px) > best && (!cut.isValid() || distance(px, cut) > NEAR_INK)) best = qAlpha(px), ink = QColor(px).toRgb();
        }
      return ink;
    }

    bool inMainToolbar(const QWidget* w) {
      for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget())
        if (qobject_cast<const QToolBar*>(p) && p->objectName() == QLatin1String("mainToolbar")) return true;
      return false;
    }

    gui::LruCache<QString, QPixmap>& inked() {
      static gui::LruCache<QString, QPixmap> kept(96);
      return kept;
    }

    class TileInkEngine : public QIconEngine {
     public:
      TileInkEngine(const QIcon& source, bool danger) : source(source), danger(danger) {}
      QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
        const QPixmap from = source.pixmap(size, scale, mode == QIcon::Disabled ? QIcon::Normal : mode, state);
        const FlTokens& t = feelStencilTokensNow();
        const QColor ink = mode == QIcon::Disabled ? t.disabledText : danger ? QColor(Qt::white) : t.onTile;
        const QString name = QStringLiteral("%1/%2/%3").arg(from.cacheKey()).arg(ink.rgba()).arg(t.tileLo.rgba());
        if (const QPixmap* hit = inked().find(name)) return *hit;
        QPixmap out = QPixmap::fromImage(flReinked(from.toImage(), ink, t.tileLo));
        out.setDevicePixelRatio(from.devicePixelRatio());
        return inked().insert(name, out);
      }
      QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }
      void paint(QPainter* p, const QRect& r, QIcon::Mode mode, QIcon::State state) override {
        p->drawPixmap(r, scaledPixmap(r.size(), mode, state, p->device() ? p->device()->devicePixelRatioF() : 1));
      }
      QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return source.actualSize(size, mode, state); }
      QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override { return source.availableSizes(mode, state); }
      QIconEngine* clone() const override { return new TileInkEngine(source, danger); }
      QString key() const override { return QStringLiteral("feelStencilTileInk"); }

     private:
      QIcon source;
      bool danger;
    };
  }  // namespace

  bool isFeelStencilDangerTile(const QWidget* w) {
    return w->objectName() == QLatin1String("dangerButton") || w->objectName() == QLatin1String("pointDelBtn") ||
           w->property("dangerCta").toBool() || w->property("toolFill").toString() == QLatin1String("danger");
  }

  QVector<TextShadow> feelStencilOnTileShadow() {
    if (feelStencilTokensNow().onTile == QColor(Qt::white)) return {{QPointF(0, 1), 1, QColor(0, 0, 0, 77)}};
    return {{QPointF(0, 1), 0, QColor(255, 255, 255, 115)}};
  }

  QVector<TextShadow> feelStencilWordShadow(const QWidget* w) {
    // tokens.css --fl-pivot-shadow: a section title's black shadow (0 1px 1px .75, a 2px halo .3); the light face's white lip.
    if (qobject_cast<const QLabel*>(w) && isNamed(w, {"sectionLabel", "tlSectionTitle", "modalSection"}))
      return feelStencilTokensNow().dark ? QVector<TextShadow>{{QPointF(0, 0), 2, QColor(0, 0, 0, 77)}, {QPointF(0, 1), 1, QColor(0, 0, 0, 191)}}
                                         : QVector<TextShadow>{{QPointF(0, 1), 0, QColor(255, 255, 255, 217)}};
    return FeelStencilLift::isTile(w) ? feelStencilOnTileShadow() : QVector<TextShadow>{};
  }

  // Each pixel's place on the line from the drawn ink to the cut is kept; the ink end of it becomes `ink`.
  QImage flReinked(const QImage& glyph, const QColor& ink, const QColor& cut) {
    QImage out = glyph.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QColor drawn = inkOf(out, cut);
    const double dr = cut.red() - drawn.red(), dg = cut.green() - drawn.green(), db = cut.blue() - drawn.blue();
    const double span = dr * dr + dg * dg + db * db;
    for (int y = 0; y < out.height(); ++y) {
      auto* row = reinterpret_cast<QRgb*>(out.scanLine(y));
      for (int x = 0; x < out.width(); ++x) {
        const QRgb px = qUnpremultiply(row[x]);
        if (qAlpha(px) == 0) continue;
        const double f = span < NEAR_INK * NEAR_INK ? 0 : std::clamp(((qRed(px) - drawn.red()) * dr + (qGreen(px) - drawn.green()) * dg +
                                                                       (qBlue(px) - drawn.blue()) * db) / span, 0.0, 1.0);
        const auto mix = [f](int a, int b) { return int(std::lround(a + (b - a) * f)); };
        row[x] = qPremultiply(qRgba(mix(ink.red(), cut.red()), mix(ink.green(), cut.green()), mix(ink.blue(), cut.blue()),
                                    int(std::lround(qAlpha(px) * ink.alphaF()))));
      }
    }
    return out;
  }

  bool flIsOneInk(const QImage& glyph, const QColor& cut) {
    const QImage img = glyph.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QColor ink = inkOf(img, cut);
    if (!ink.isValid()) return false;
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) {
        const QRgb px = qUnpremultiply(img.pixel(x, y));
        if (qAlpha(px) > 160 && distance(px, ink) > NEAR_INK && (!cut.isValid() || distance(px, cut) > NEAR_INK)) return false;
      }
    return true;
  }

  FeelStencilTileGlyphs::~FeelStencilTileGlyphs() {
    for (const Worn& w : std::as_const(worn))
      if (w.button && w.button->icon().cacheKey() == w.wornKey) w.button->setIcon(w.original);
  }

  void FeelStencilTileGlyphs::wear(QAbstractButton* b) {
    for (auto it = worn.begin(); it != worn.end();) it = it->button ? std::next(it) : worn.erase(it);
    const QIcon now = b->icon();
    const auto it = worn.constFind(b);
    if (it != worn.cend() && it->wornKey == now.cacheKey()) return;
    worn.remove(b);
    if (now.isNull() || inMainToolbar(b) || !FeelStencilLift::isTileFace(b)) return;
    const QSize probe = b->iconSize().isValid() ? b->iconSize() : QSize(16, 16);
    if (!flIsOneInk(now.pixmap(probe, 2.0).toImage(), feelStencilTokensNow().tileLo)) return;
    const QIcon dressed(new TileInkEngine(now, isFeelStencilDangerTile(b)));
    worn.insert(b, Worn{b, now, dressed.cacheKey()});
    b->setIcon(dressed);
  }

}  // namespace stencil::support
