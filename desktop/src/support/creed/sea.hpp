#pragma once
// The creed page's sea of light on one offscreen layer (browser js/ui/creed/sea.js): field.hpp poses every mote each
// frame, each drawn as a cached glow sprite in its depth's colour, added as light; near ones wide and soft, out of
// focus. Its colours are the accent's (inks.hpp --cr-mote-near, --cr-mote, --cr-mote-far).
#include "field.hpp"

#include <QColor>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QVector>

namespace stencil::support {

  class CreedSea {
   public:
    // The motes and their sprites for the stops near to far; built once per colour set.
    CreedSea(const QColor& near, const QColor& mid, const QColor& far);
    // The sea at `t` s on a `size` window, at min(`dpr`, the table's dprMax): kept, and reused while asked the same.
    const QImage& frame(double t, const QSize& size, qreal dpr);
    bool isFor(const QColor& near, const QColor& mid, const QColor& far) const;
    // Where the last frame's motes lie, in the window's logical px: the rest of the layer is clear.
    QRectF litRect() const { return lit; }

    static constexpr int SPRITE_PX = 64;

   private:
    CreedField spec;
    QVector<FieldMote> motes;
    QVector<QImage> sprites[2];   // crisp, then soft; one per depth colour
    QColor stops[3];
    QImage layer;
    double layerT = -1;   // the time `layer` holds, s; -1 = none yet
    QRectF lit;
  };

  // A disc of light SPRITE_PX wide: a bright core in a halo (`soft` = an even, out-of-focus disc).
  QImage creedSprite(const QColor& color, bool soft);

}  // namespace stencil::support
