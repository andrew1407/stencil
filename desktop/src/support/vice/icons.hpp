#pragma once
// The vice skin's icons (common/config/iconsVice.json over the qrc): every glyph a map-legend weapon card's — solid
// pieces in a cyan-to-pink sheen, each in a heavy dark outline under a white shine — on a 32 grid. Twin of
// browser/js/ui/vice/icons.js, composed part for part; the sheen's stops are the table's (Qt's SVG reads no var()).
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QString>

namespace stencil::support {

  // A tile's state re-colours the sheen's three stops (glyphs.css --vc-g1..3); an empty stop keeps the table's.
  struct ViceSheen { QString g1, g2, g3; };
  // glyphs.css: chosen, the sheen runs cyan to the accent's pink; dead, it greys; ground.css: the drop hint's bulb burns yellow.
  ViceSheen viceChosenSheen(const QColor& pink);
  // glyphs.css svg.ic-more, svg.ic-dots: the "⋯" in the accent's pink, every state — srgb mixes 55% to white, 80% to black.
  ViceSheen viceDotsSheen(const QColor& pink);
  inline const ViceSheen VICE_DEAD_SHEEN{QStringLiteral("#c9c6d1"), QStringLiteral("#9792a3"), QStringLiteral("#6d6879")};
  inline const ViceSheen VICE_BULB_SHEEN{QStringLiteral("#fff6b8"), QStringLiteral("#ffd93d"), QStringLiteral("#f0a800")};

  bool hasViceIcon(const QString& name);
  // The glyph's inner art with its own gradient `id` in `stops` (browser viceIconArt); empty for an unknown name.
  QString viceIconArt(const QString& name, const QString& id, const ViceSheen& stops = {});
  // A complete <svg> document, or empty for an unknown name (the iconSet hook).
  QString viceIconSvg(const QString& name, const ViceSheen& stops = {});
  // The glyph as a raster, `scale` device pixels a 1/16 of its side; null for an unknown name.
  QImage viceIconImage(const QString& name, int scale);
  // The glyph at `size` logical px and `gap` px of slack after it, in `stops`, under glyphs.css's .ic drop
  // (0 1px 0 rgba(0,0,0,.45)) unless `dropped` is false, as a dead tile's has none.
  QPixmap viceIconPixmap(const QString& name, int size, qreal dpr, int gap, const ViceSheen& stops, bool dropped);
  // Every mode and state of a glyph a tile shows: at rest and hovered the table's sheen, chosen (QIcon::On) the hot
  // one, disabled the grey without its drop. False, adding nothing, for a name the table lacks.
  bool addViceIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap);

}  // namespace stencil::support
