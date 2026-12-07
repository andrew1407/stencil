#include "ground.hpp"

#include "../haze/noise.hpp"

#include <QPixmap>
#include <QRadialGradient>

#include <cmath>

namespace stencil::support {

  namespace {
    constexpr int NEAR_TILE = 420, FAR_TILE = 760;
    constexpr double NEAR_MS = 38000, FAR_MS = 64000;
    constexpr int TICK_PX = 10;

    // The tile at `side` px, once per face: the far sheet is the same smoke scaled to 760.
    const QPixmap& sheetOf(bool dark, int side) {
      static QPixmap kept[2][2];
      QPixmap& slot = kept[dark ? 1 : 0][side == NEAR_TILE ? 0 : 1];
      if (slot.isNull()) {
        const QImage& tile = destinySmokeTile(dark);
        slot = QPixmap::fromImage(side == tile.width() ? tile : tile.scaled(side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
      }
      return slot;
    }

    // body::before / ::after: fixed at inset -20% -10% -20% -60%, the tile at its corner, slid right by `drift`.
    void paintSheet(QPainter& p, const QRect& area, const QRect& clip, const QPixmap& tile, double drift, double opacity) {
      QBrush brush(tile);
      brush.setTransform(QTransform::fromTranslate(area.left() - 0.6 * area.width() + drift, area.top() - 0.2 * area.height()));
      p.save();
      p.setOpacity(opacity);
      p.fillRect(clip & area, brush);
      p.restore();
    }
  }  // namespace

  const QImage& destinySmokeTile(bool dark) {
    static const QImage night = hazeTile({420, 0.006, 4, 4, {0.66, 0.58, 0.57}, 0.6, -0.16});
    static const QImage day = hazeTile({420, 0.006, 4, 4, {0.24, 0.23, 0.23}, 0.85, -0.2});
    return dark ? night : day;
  }

  QPointF destinySmokeDrift(qint64 ms) {
    if (ms <= 0) return {0, 0};
    return {std::fmod(double(ms), NEAR_MS) / NEAR_MS * NEAR_TILE, std::fmod(double(ms), FAR_MS) / FAR_MS * FAR_TILE};
  }

  void paintDestinyGround(QPainter& p, const QRect& area, const QRect& clip, const DestinyTokens& t, bool dark, qint64 ms) {
    p.fillRect(clip & area, t.ground);
    const QPointF drift = destinySmokeDrift(ms);
    paintSheet(p, area, clip, sheetOf(dark, NEAR_TILE), drift.x(), 0.9);
    paintSheet(p, area, clip, sheetOf(dark, FAR_TILE), drift.y(), 0.55);
    // .container::before: radial-gradient(ellipse at 50% 40%, transparent 45%, vignette 100%), out to the far corner.
    const QPointF c(area.left() + area.width() * 0.5, area.top() + area.height() * 0.4);
    const double rx = area.width() * 0.5 * std::sqrt(2.0), ry = area.height() * 0.6 * std::sqrt(2.0);
    if (rx < 1 || ry < 1) return;
    QRadialGradient g(QPointF(0, 0), 1);
    QColor clear = t.vignette;
    clear.setAlpha(0);
    g.setColorAt(0.45, clear);
    g.setColorAt(1, t.vignette);
    QBrush brush(g);
    brush.setTransform(QTransform::fromScale(rx, ry) * QTransform::fromTranslate(c.x(), c.y()));
    p.fillRect(clip & area, brush);
  }

  void paintDestinyTicks(QPainter& p, const QRect& box, const QColor& ink) {
    const int l = box.left(), r = box.right() + 1, tp = box.top(), b = box.bottom() + 1;
    for (const QRect& tick : {QRect(l, tp, TICK_PX, 1), QRect(l, tp, 1, TICK_PX), QRect(r - TICK_PX, tp, TICK_PX, 1), QRect(r - 1, tp, 1, TICK_PX),
                              QRect(l, b - 1, TICK_PX, 1), QRect(l, b - TICK_PX, 1, TICK_PX), QRect(r - TICK_PX, b - 1, TICK_PX, 1),
                              QRect(r - 1, b - TICK_PX, 1, TICK_PX)})
      p.fillRect(tick, ink);
  }

  void paintDestinyPanel(QPainter& p, const QRect& box, const DestinyTokens& t) {
    if (box.width() < 2 || box.height() < 2) return;
    p.fillRect(box, t.panel);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor(0, 0, 0, 140));   // inset 0 0 0 1px rgba(0, 0, 0, .55)
    p.drawRect(box.adjusted(1, 1, -2, -2));
    p.setPen(t.rule);
    p.drawRect(box.adjusted(0, 0, -1, -1));
    p.restore();
    paintDestinyTicks(p, box, t.ruleHi);
  }

}  // namespace stencil::support
