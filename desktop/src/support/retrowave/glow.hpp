#pragma once
// The retrowave skin's light without a box-shadow: a CSS `0 0 B color` (outer or inset) round a rounded box as a
// pre-rendered 9-slice — the corners and one pixel of each edge drawn and blurred once per colour, reach, corner and
// scale, then stretched over any box. Browser twin: the box-shadows of css/retrowave/ (backdrop, tiles, glow, windows).
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QRect>
#include <QVector>

#include <functional>

#include "tokens.hpp"

class QWidget;

namespace stencil::support {

  // One box-shadow layer: its blur (px, CSS: a Gaussian of sigma blur / 2) and its colour, alpha carried.
  struct RwShadow { double blur = 0; QColor color; bool inset = false; };

  // Three box passes of radius `r` per axis on a premultiplied image, in place: a Gaussian of σ² = r(r + 1). Past the
  // image its edge repeats (`extend`, a 9-slice's stretched side), or lies clear, as round a text-shadow's glyphs.
  void rwBoxBlur(QImage& img, int r, bool extend);
  // A canvas shadowBlur of `sigma`, edges extended or clear.
  void rwBlur(QImage& img, double sigma, bool extend = true);

  // How far past its box an outer layer of `blur` reaches (3 sigma), in px.
  inline int rwReach(double blur) { return int(blur * 1.5 + 1.5); }

  // `layers` round (outer) and within (inset) `box`, its corner `radius`; the outer light never falls inside the box,
  // as CSS clips an outer shadow there. Cached: a frame of any size reuses its 9-slice.
  void paintShadows(QPainter& p, const QRect& box, double radius, const QVector<RwShadow>& layers);

  // Ink's glow (a text-shadow): `ink` draws in each layer's colour on a `size` + 2·pad canvas (logical px, the painter at
  // `dpr`); each layer blurs by its CSS blur and they stack. Past the canvas the blur reads its edge (`extend`) or
  // nothing. Kept in the 9-slices' cache under `key` joined with the size, pad, layers and scale.
  QPixmap rwInkGlow(size_t key, const QSize& size, int pad, qreal dpr, const QVector<RwShadow>& layers,
                    const std::function<void(QPainter&, const QColor&)>& ink, bool extend = true);

  // A label whose words glow under the skin (browser text-shadow): a window's title, a section's caption.
  bool hasTextGlow(const QWidget* w);
  // `label`'s words' glow, its top-left at `at` in `p`'s space, lit by --rw-on `on` (a title dims with its frame).
  void paintTextGlow(QPainter& p, const QWidget* label, const QPoint& at, const RetrowaveTokens& t, double on);

  // The 9-slices cached so far (bounded), for a test that the cache neither leaks nor misses.
  int rwShadowCacheSize();

}  // namespace stencil::support
