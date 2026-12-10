#pragma once
// A CSS text-shadow under words a painter lays itself (a tab strip's labels): each copy in its colour, offset and
// blurred as the css blurs it (a Gaussian of sigma blur / 2), cached per string, font, colour and scale; the words
// themselves are the caller's to draw over them.
#include "textRun.hpp"

class QPainter;
class QRectF;
class QString;

namespace stencil::support {

  // Under `text` as p.drawText(box, flags, text) would lay it in the painter's font; `layers` in paint order.
  void drawTextShadow(QPainter& p, const QRectF& box, int flags, const QString& text, const QVector<TextShadow>& layers);

}  // namespace stencil::support
