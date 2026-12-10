#pragma once
// The playstencil skin's glyph art (browser js/ui/playstencil/icons.js): a dozen redrawn solid (the shortcuts a cog, the
// picture a camera, the network a globe, chat a speech bubble…); every other one the line-art on its 24 grid in a
// heavier stroke, its closed shapes faintly filled (tiles.css .ps-line), so its hover hooks keep their origins. Each is
// lit top to foot; Qt's SVG reads no currentColor or color-mix, so the inks are baked, every one a fixed-width hex.
#include <QColor>
#include <QString>
#include <QStringList>

namespace stencil::support {

  // A glyph's inks: the face, its lit foot and the cut lines on a solid face (the globe's meridians).
  struct PsGlyphInk { QColor ink, foot, cut; };

  QStringList playStencilSolidNames();
  // The solid face's markup, `%g` its gradient's id; empty for a line glyph.
  QString playStencilSolid(const QString& name);
  // A complete <svg> document on the 24 grid in `inks`; empty for a name the line-art does not have.
  QString playStencilIconSvg(const QString& name, const PsGlyphInk& inks);
  // color-mix(in oklab, `a` k, `b`): the glyph's foot, `a` its face.
  QColor psOklabMix(const QColor& a, double k, const QColor& b);

}  // namespace stencil::support
