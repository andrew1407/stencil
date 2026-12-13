#pragma once
// The blurred copies of text runs textRun.cpp lays under a widget's words, kept between paints and keyed by
// everything that shapes a copy's pixels: the run's text and font, the shadow's colour and blur, the device scale and
// the run's place within a pixel (in eighths).
#include <QFont>
#include <QImage>
#include <QPointF>
#include <QRgb>
#include <QString>

namespace stencil::support::runCache {

  struct RunKey {
    QString text;
    QFont font;
    QRgb rgba = 0;
    double blur = 0, scaleX = 1, scaleY = 1;
    long eighthX = 0, eighthY = 0;
    bool operator==(const RunKey& o) const {
      return text == o.text && font == o.font && rgba == o.rgba && blur == o.blur && scaleX == o.scaleX &&
             scaleY == o.scaleY && eighthX == o.eighthX && eighthY == o.eighthY;
    }
  };

  struct BlurredRun {
    QImage image;
    QPointF from;   // the copy's corner from the run's origin, in the run's own coordinates
  };

  const BlurredRun* find(const RunKey& key);
  const BlurredRun& keep(const RunKey& key, const BlurredRun& run);

}  // namespace stencil::support::runCache
