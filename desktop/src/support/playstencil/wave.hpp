#pragma once
// The playstencil wave (browser js/ui/playstencil/wave.js paintWave and image.js): every ribbon's glow band and strands
// and the sparkles at `t` s, in `color` faded out at both ends, on a cleared layer; and the picture the word puts on an
// empty canvas, a blue sky with a highlight at its top right, the wave over it.
#include "rules.hpp"

#include <QColor>
#include <QImage>

class QPainter;

namespace stencil::support {

  // Onto a transparent w×h layer: `light` adds the wave (CompositionMode_Plus, the browser's 'lighter'), else lays it as ink.
  void paintPlayStencilWave(QPainter& p, const QVector<PsSparkleSeed>& seeds, const QColor& color, double t, int w, int h,
                            const PsWaveSpec& spec, bool light = true);
  // Painted once per call, at the table's size.
  QImage paintPlayStencilImage();

}  // namespace stencil::support
