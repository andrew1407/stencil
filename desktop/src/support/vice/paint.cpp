#include "paint.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

namespace stencil::support {

  namespace {
    constexpr int BAR_W = 200, BAR_H = 40;          // the stretched bar's own pixels
    constexpr double TILE_RADIUS = 9;               // tiles.css: a tile's corner (px)
    constexpr int BARS_KEPT = 24;
    // tokens.css --vc-frame-size: a window rim's wedge depth (px) per side, its deep and its shallow end.
    constexpr double RIM_TOP = 20, RIM_TOP_LOW = 7, RIM_BOTTOM = 30, RIM_BOTTOM_LOW = 7;
    constexpr double RIM_LEFT = 20, RIM_LEFT_LOW = 7, RIM_RIGHT = 13, RIM_RIGHT_LOW = 8;

    QString cachePath(const QString& name) {
      return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + '/' + name + QStringLiteral(".png");
    }

    // The paths this process wrote: a file is written once a run, so one an older build left is never read.
    QSet<QString>& written() {
      static QSet<QString> paths;
      return paths;
    }

    // Through a QSaveFile: a sheet loading the picture meanwhile reads the old file whole or the new one.
    void writeOnce(const QString& path, const QImage& img) {
      QDir().mkpath(QFileInfo(path).absolutePath());
      QSaveFile file(path);
      if (file.open(QIODevice::WriteOnly) && img.save(&file, "PNG") && file.commit()) written().insert(path);
    }

    // A custom accent names a ringed bar of its own: the newest BARS_KEPT stay, more than the running instances wear.
    void dropOldBars() {
      const QDir dir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
      const QStringList bars = dir.entryList({QStringLiteral("vice-bar-*.png")}, QDir::Files, QDir::Time);
      for (int i = BARS_KEPT; i < bars.size(); ++i)
        if (!written().contains(dir.filePath(bars[i]))) QFile::remove(dir.filePath(bars[i]));
    }

    QImage veiled(const QColor& veil) {
      QImage img = viceCamoTile().copy();
      QPainter p(&img);
      p.fillRect(img.rect(), veil);
      p.end();
      return img;
    }

    QPolygonF slant(double w, double h) {
      return QPolygonF({QPointF(0.025 * w, 0.06 * h), QPointF(w, 0), QPointF(0.975 * w, h), QPointF(0, 0.92 * h)});
    }

    QImage barImage(const QColor& fill, const QColor& ring) {
      QImage img(BAR_W, BAR_H, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      QPainterPath bar;
      bar.addPolygon(slant(BAR_W, BAR_H));
      bar.closeSubpath();
      p.fillPath(bar, fill);
      if (ring.isValid()) {   // windows.css [aria-selected]::after: the slant less the slant 3px in
        QPainterPath inner;
        inner.addPolygon(QPolygonF({QPointF(0.025 * BAR_W + 3, 0.06 * BAR_H + 2.5), QPointF(BAR_W - 3, 2.5),
                                    QPointF(0.975 * BAR_W - 3, BAR_H - 2.5), QPointF(3, 0.92 * BAR_H - 2.5)}));
        inner.closeSubpath();
        p.fillPath(bar.subtracted(inner), ring);
      }
      p.end();
      return img;
    }
  }  // namespace

  const QImage& viceCardTile(bool deep) {
    static const QImage tiles[2] = {veiled(VC_VEIL), veiled(VC_VEIL_DEEP)};
    return tiles[deep ? 1 : 0];
  }

  QString viceCardImagePath(bool deep) {
    const QString path = cachePath(deep ? QStringLiteral("vice-card-deep") : QStringLiteral("vice-card"));
    if (!written().contains(path)) writeOnce(path, viceCardTile(deep));
    return path;
  }

  QString viceBarImagePath(const QColor& fill, const QColor& ring) {
    const QString path = cachePath(QStringLiteral("vice-bar-%1%2").arg(fill.name(QColor::HexArgb).mid(1), ring.isValid() ? '-' + ring.name().mid(1) : QString()));
    if (written().contains(path)) return path;
    writeOnce(path, barImage(fill, ring));
    dropOldBars();
    return path;
  }

  QPainterPath viceCardPath(const QRectF& b, bool dropsRight) {
    const double foot = std::min(VC_CUT_B, b.height() * 0.22);
    QPainterPath path;
    path.addPolygon(QPolygonF({QPointF(b.left() + VC_LEAN_L, b.top() + (dropsRight ? 0 : VC_CUT_T)),
                               QPointF(b.right() - VC_LEAN_R, b.top() + (dropsRight ? VC_CUT_T : 0)),
                               QPointF(b.right(), b.bottom() - foot), QPointF(b.left(), b.bottom())}));
    path.closeSubpath();
    return path;
  }

  void paintViceCard(QPainter& p, const QPainterPath& shape) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrushOrigin(0, 0);
    p.fillPath(shape, QBrush(viceCardTile(false)));   // the camo under its veil, the sheets' card picture
    p.restore();
  }

  void paintViceRim(QPainter& p, const QRectF& b) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(VC_BLACK);
    const double l = b.left(), t = b.top(), rt = b.right(), bt = b.bottom();
    p.drawPolygon(QPolygonF({QPointF(l, t), QPointF(rt, t), QPointF(rt, t + RIM_TOP_LOW), QPointF(l, t + RIM_TOP)}));
    p.drawPolygon(QPolygonF({QPointF(l, bt), QPointF(rt, bt), QPointF(rt, bt - RIM_BOTTOM), QPointF(l, bt - RIM_BOTTOM_LOW)}));
    p.drawPolygon(QPolygonF({QPointF(l, t), QPointF(l + RIM_LEFT, t), QPointF(l + RIM_LEFT_LOW, bt), QPointF(l, bt)}));
    p.drawPolygon(QPolygonF({QPointF(rt, t), QPointF(rt - RIM_RIGHT, t), QPointF(rt - RIM_RIGHT_LOW, bt), QPointF(rt, bt)}));
    p.restore();
  }

  void paintViceTile(QPainter& p, const QRectF& r, const ViceTileState& s, const ViceTokens& t) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    const double w = r.width(), h = r.height();
    const QRectF body = r.adjusted(1, 1, -1, -3);
    const bool lit = (s.hover || s.active) && !s.disabled;
    if (lit && !s.whole) {   // --vc-slant-px: the bar, in px so a small control keeps its slant
      QPainterPath bar;
      bar.addPolygon(QPolygonF({r.topLeft() + QPointF(7, 3), r.topRight(), r.topLeft() + QPointF(w - 7, h), r.topLeft() + QPointF(0, h - 3)}));
      bar.closeSubpath();
      p.fillPath(bar, t.green);   // tiles.css: danger reddens the resting tile alone
      if (s.active) {   // tiles.css ::after: the slant's ring, the inner bar traced back as a hole
        QPainterPath hole;
        hole.addPolygon(QPolygonF({r.topLeft() + QPointF(9, 5), r.topLeft() + QPointF(w - 2.5, 2), r.topLeft() + QPointF(w - 9, h - 2),
                                   r.topLeft() + QPointF(2.5, h - 5)}));
        hole.closeSubpath();
        p.fillPath(bar.subtracted(hole), t.pink);
      }
      p.restore();
      return;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(t.black);
    p.drawRoundedRect(body.translated(0, 2), TILE_RADIUS, TILE_RADIUS);   // the 2px drop
    const QColor fill = s.disabled ? t.dead : lit || s.primary ? t.green : s.danger ? t.danger : t.blue;
    p.setPen(QPen(t.black, 2));
    p.setBrush(fill);
    p.drawRoundedRect(body, TILE_RADIUS, TILE_RADIUS);
    if (lit && s.active) {
      p.setPen(QPen(t.pink, 2));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(body.adjusted(2, 2, -2, -2), TILE_RADIUS - 2, TILE_RADIUS - 2);
    }
    p.restore();
  }

}  // namespace stencil::support
