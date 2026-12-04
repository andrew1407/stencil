#pragma once

// Which edge a chat drag arms — the browser's dockZoneFor (ui/chat/geometry.js), pinned by
// common/fixtures/chat/dockZones.json. Pure arithmetic in the area's own coordinates.
#include <QPoint>
#include <QRectF>
#include <QSize>
#include <algorithm>
#include <cmath>
#include <optional>

namespace stencil::gui {

  // 0 left, 1 right, 2 top, 3 bottom; -1 none. Every `band`-deep edge band the cursor or `window` overlaps (edges
  // included) is armed, and the one nearest `cursor` wins, then the cursor's nearer edge.
  inline int dockZoneFor(const std::optional<QRectF>& window, const QPointF& cursor, const QSizeF& area, double band) {
    const double w = area.width(), h = area.height(), x = cursor.x(), y = cursor.y();
    const QRectF r = window.value_or(QRectF(cursor, QSizeF(0, 0)));
    const double zones[4][4] = {{0, 0, band, h}, {w - band, 0, w, h}, {0, 0, w, band}, {0, h - band, w, h}};
    const double edge[4] = {x, w - x, y, h - y};
    int best = -1;
    double bestGap = 0;
    for (int i = 0; i < 4; ++i) {
      const auto& z = zones[i];
      const double gap = std::hypot(std::max({z[0] - x, 0.0, x - z[2]}), std::max({z[1] - y, 0.0, y - z[3]}));
      if (gap > 0 && (r.left() > z[2] || r.left() + r.width() < z[0] || r.top() > z[3] || r.top() + r.height() < z[1])) continue;
      if (best < 0 || gap < bestGap || (gap == bestGap && edge[i] < edge[best])) {
        best = i;
        bestGap = gap;
      }
    }
    return best;
  }

}  // namespace stencil::gui
