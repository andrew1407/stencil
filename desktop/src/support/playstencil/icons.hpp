#pragma once
// The playstencil skin's glyphs as Qt wears them (browser css/playstencil/tiles.css .ic): bold and white (grey on a pale
// pick) over a soft drop, glowing in the halo under the pointer, dim and bare dead; the toolbar's bare glyphs swell 1.25x
// and glow hovered, sit 1.15x in the halo chosen, the danger ones pale red. Art from glyphs.hpp.
#include "glyphs.hpp"

#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QString>

namespace stencil::support {

  // A drop-shadow(0 `dy`px `blurPx`px `color`) under the glyph; an invalid colour = none. `scale` swells it about its centre.
  struct PsGlyphFx { QColor color; qreal dy = 0, blurPx = 0, scale = 1; };

  // The session's glyph inks in `ink` (the face's own, or the dim, or the danger glyph).
  PsGlyphInk psInksNow(const QColor& ink);
  // A complete document (posed or at rest) at `size` logical px, `gap` px of slack after it.
  // `pad` px of room round it, for a swell and glow that outgrow the glyph's box.
  QPixmap psDocPixmap(const QString& doc, int size, qreal dpr, int gap, const PsGlyphFx& fx, int pad = 0);
  // Every mode and state: the ink over its drop at rest and chosen, haloed hovered, the dim ink bare dead.
  bool addPlayStencilIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap);
  // A posed document (iconMotion) in the same states; `tool` 0 a toolbar glyph, 1 a danger one, -1 any other.
  QIcon playStencilPosedIcon(const QString& doc, int size, qreal dpr, int gap, int tool);
  // tiles.css #controls-body .btn-icon .ic: the toolbar's bare glyph.
  QIcon playStencilToolIcon(const QString& name, bool danger, int size, qreal dpr);
  // The toolbar glyph's hovered or chosen picture `drawn` as its button's icon drew it, whole on a canvas PS_TOOL_ROOM_PX wider
  // each side; null for any other picture.
  inline constexpr int PS_TOOL_ROOM_PX = 8;
  inline constexpr qreal PS_TOOL_DISC_PX = 17;   // the 36px key's radius inside its 1px rim
  QPixmap playStencilToolRoom(const QPixmap& drawn);
  // How many whole pictures are kept, each for as long as an icon that holds its boxed one lives: a test counts them.
  int playStencilToolRoomCount();
  // The empty canvas's card glyph, haloed `hot`.
  QImage playStencilIdleGlyph(bool hot, int size, qreal dpr);

}  // namespace stencil::support
