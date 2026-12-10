#pragma once
// A skin's hovered mark as its look paints it (SkinLookStrategy::paintMarkHover), for the skin suites: how much light
// stands clear of the grown mark at one point of its glow's breath.
#include "../../../src/support/skin/SkinLookStrategy.hpp"

#include <QImage>
#include <QPainter>
#include <QPixmap>

namespace stencil::support {

  // The alpha 8px above a 32px mark's resting edge, fully risen and `breath` (0..1) into the loop; -1 where the
  // skin leaves the mark to the theme.
  inline int hoveredMarkLight(double breath) {
    constexpr int SIDE = 120, MARK = 32;
    QPixmap mark(MARK, MARK);
    mark.fill(Qt::white);
    QImage out(SIDE, SIDE, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    const bool own = skinLook().paintMarkHover(p, mark, QPointF(SIDE / 2.0, SIDE / 2.0), QSizeF(MARK, MARK), 1.0, breath);
    p.end();
    return own ? qAlpha(out.pixel(SIDE / 2, SIDE / 2 - MARK / 2 - 8)) : -1;
  }

}  // namespace stencil::support
