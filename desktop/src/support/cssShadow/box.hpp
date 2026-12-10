#pragma once
// A CSS outer box-shadow, exact: offset, blur (a Gaussian of sigma blur / 2), spread and border-radius. A square box's
// alpha is the product of two erf profiles; a rounded one's coverage is integrated by rows (rounded.hpp). Never under
// the box, as CSS clips it there. Browser twins: css/feelstencil/ --fl-shadow, --fl-glow; css/playstencil/ --ps-shadow.
#include <QColor>
#include <QPointF>
#include <QRectF>

class QPainter;

namespace stencil::support {

  struct CssShadow { QPointF at; double blur = 0; double spread = 0; QColor color; double radius = 0; };

  // The shadow's alpha at `x` px from the shadow box's near edge, the box `extent` px long (one axis of the product).
  double cssShadowProfile(double x, double extent, double blur);
  // Under the painter's scale and the device's dots; the shadow image is cached per size, blur, spread and colour.
  void paintCssShadow(QPainter& p, const QRectF& box, const CssShadow& s);
  int cssShadowCacheSize();
  // The shadow's corner radius for a box corner of `radius` spread by `spread` (css-backgrounds' spread radius).
  double cssSpreadRadius(double radius, double spread);

}  // namespace stencil::support
