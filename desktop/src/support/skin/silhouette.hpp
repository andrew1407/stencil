#pragma once
// A picture's own shape in one flat colour (source-in over its alpha), a QImage's or a QPixmap's: a dead glyph's
// relief (icon/iconSet.cpp), a vice glyph's drop and the mark's shadow (vice/icons.cpp, vice/mark.cpp).
#include <QColor>
#include <QPainter>

namespace stencil::support {

  template <typename Picture>
  Picture silhouetteOf(Picture art, const QColor& c) {
    QPainter p(&art);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(art.rect(), c);
    p.end();
    return art;
  }

}  // namespace stencil::support
